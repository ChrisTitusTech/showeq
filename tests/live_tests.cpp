// SPDX-License-Identifier: GPL-2.0-or-later
#include "memory.h"
#include "viewer.h"
#include <QDockWidget>
#include <QFile>
#include <QGraphicsEllipseItem>
#include <QGraphicsPathItem>
#include <QGraphicsScene>
#include <QGraphicsSimpleTextItem>
#include <QInputDialog>
#include <QJsonDocument>
#include <QMenuBar>
#include <QSettings>
#include <QStatusBar>
#include <QTableView>
#include <QTemporaryDir>
#include <QWheelEvent>
#include <QtTest>
#include <cstring>
#include <limits>

struct Fixture {
    Live::Profile p = Live::Profile::load(QString(TEST_PROFILE));
    QMap<quint64, QByteArray> blocks;
    quint64 base = 0x1000000, local = 0x20000, manager = 0x30000, other = 0x40000;
    template <typename T> static void store(QByteArray &b, int at, T value) {
        std::memcpy(b.data() + at, &value, sizeof(T));
    }
    void pointer(quint64 at, quint64 value) {
        QByteArray b(8, 0);
        store(b, 0, value);
        blocks[at] = b;
    }
    Fixture() {
        blocks[base] = "MZ";
        blocks[base + p.dateRva] = p.date.toLatin1() + QByteArray(16 - p.date.size(), 0);
        blocks[base + p.timeRva] = p.time.toLatin1() + QByteArray(12 - p.time.size(), 0);
        pointer(base + p.playerRva, local);
        pointer(base + p.managerRva, manager);
        pointer(base + p.targetRva, other);
        blocks[base + p.conInitializedRva] = QByteArray(1, char(1));
        QByteArray table(p.conLevels * p.conLevels, char(4));
        table[115 * p.conLevels + 115] = char(5);
        blocks[base + p.conTableRva] = table;
        pointer(manager + p.first, local);
        QByteArray zone(256, 0);
        std::memcpy(zone.data(), "testzone", 8);
        std::memcpy(zone.data() + 128, "Test Zone", 9);
        blocks[base + p.zoneRva] = zone;
        QByteArray player(p.recordSize, 0);
        std::memcpy(player.data() + p.displayName, "Test Player", 11);
        store(player, p.id, quint32(1));
        store(player, p.level, quint8(115));
        store(player, p.targetable, quint8(1));
        store(player, p.x, float(10));
        store(player, p.y, float(20));
        store(player, p.z, float(30));
        store(player, p.hp, qint64(50));
        store(player, p.maxHp, qint64(100));
        store(player, p.next, other);
        blocks[local] = player;
        auto npc = player;
        std::memset(npc.data() + p.displayName, 0, 64);
        std::memcpy(npc.data() + p.displayName, "a wolf", 6);
        store(npc, p.id, quint32(2));
        store(npc, p.type, quint8(1));
        store(npc, p.next, quint64(0));
        blocks[other] = npc;
    }
    QByteArray read(quint64 address, int n) const {
        for (auto it = blocks.cbegin(); it != blocks.cend(); ++it)
            if (address >= it.key() &&
                address + quint64(n) <= it.key() + quint64(it.value().size()))
                return it.value().mid(int(address - it.key()), n);
        return {};
    }
    Live::Snapshot snapshot() {
        return Live::readSnapshot([this](quint64 a, int n) { return read(a, n); }, base, p);
    }
};
class LiveTests : public QObject {
    Q_OBJECT
  private slots:
    void init() {
        QSettings settings;
        settings.clear();
        settings.sync();
    }
    void validSnapshot() {
        Fixture f;
        auto s = f.snapshot();
        QCOMPARE(s.character, QString("Test Player"));
        QCOMPARE(s.zone, QString("testzone"));
        QCOMPARE(s.spawns.size(), 2);
        QCOMPARE(s.target, quint32(2));
        QCOMPARE(s.player.hpPercent, 50.0);
        QCOMPARE(s.player.x, 10.0);
    }
    void mountsUseOtherBeforePet() {
        Fixture f;
        Fixture::store(f.blocks[f.other], f.p.rider, quint64(0x50000));
        Fixture::store(f.blocks[f.other], f.p.owner, quint32(42));
        auto mount = f.snapshot().spawns.at(1);
        QVERIFY(mount.mount);
        QCOMPARE(mount.type, QString("Other"));
        Fixture::store(f.blocks[f.other], f.p.rider, quint64(0));
        QCOMPARE(f.snapshot().spawns.at(1).type, QString("Pet"));
        std::memset(f.blocks[f.other].data() + f.p.displayName, 0, 64);
        std::memcpy(f.blocks[f.other].data() + f.p.displayName, "Tums`s Mount", 12);
        QVERIFY(f.snapshot().spawns.at(1).mount);
        QCOMPARE(f.snapshot().spawns.at(1).type, QString("Other"));
        auto snapshot = f.snapshot();
        MapView map;
        map.setSnapshot(snapshot, {}, QStringList{"PC", "NPC", "Pet"}, false);
        QCOMPARE(map.visibleSpawns(), 1);
        map.setSnapshot(snapshot, {}, QStringList{"PC", "NPC", "Pet", "Other"}, false);
        QCOMPARE(map.visibleSpawns(), 2);
        Fixture::store(f.blocks[f.other], f.p.type, quint8(0));
        QVERIFY(!f.snapshot().spawns.at(1).mount);
        QCOMPARE(f.snapshot().spawns.at(1).type, QString("PC"));
        Fixture::store(f.blocks[f.other], f.p.type, quint8(2));
        QVERIFY(!f.snapshot().spawns.at(1).mount);
        QCOMPARE(f.snapshot().spawns.at(1).type, QString("Corpse"));
    }
    void clientConTableDecoded() {
        Fixture f;
        for (int code = 1; code <= 7; ++code) {
            f.blocks[f.base + f.p.conTableRva][115 * f.p.conLevels + code] = char(code);
            Fixture::store(f.blocks[f.other], f.p.level, quint8(code));
            QCOMPARE(int(f.snapshot().spawns.at(1).con), code);
        }
        QCOMPARE(f.snapshot().player.level, 115);
        QCOMPARE(f.snapshot().player.con, Live::Con::White);
    }
    void invalidConTableRejected() {
        Fixture f;
        f.blocks[f.base + f.p.conInitializedRva][0] = char(0);
        QVERIFY_EXCEPTION_THROWN(f.snapshot(), Live::Error);
        f.blocks[f.base + f.p.conInitializedRva][0] = char(1);
        f.blocks[f.base + f.p.conTableRva][115 * f.p.conLevels + 1] = char(8);
        QVERIFY_EXCEPTION_THROWN(f.snapshot(), Live::Error);
    }
    void targetAndSearchPreserveConColor() {
        Fixture f;
        Fixture::store(f.blocks[f.other], f.p.level, quint8(110));
        auto snapshot = f.snapshot();
        MapView map;
        map.setSnapshot(snapshot, "wolf", QStringList{"PC", "NPC"}, true);
        bool dot = false, name = false, ring = false;
        for (auto *item : map.scene()->items()) {
            if (auto *ellipse = dynamic_cast<QGraphicsEllipseItem *>(item)) {
                if (ellipse->brush().style() == Qt::NoBrush) {
                    ring = true;
                    continue;
                }
                if (ellipse->toolTip().startsWith("a wolf")) {
                    dot = true;
                    QCOMPARE(ellipse->brush().color(), spawnConColor(Live::Con::Blue));
                }
            }
            if (auto *label = dynamic_cast<QGraphicsSimpleTextItem *>(item))
                if (label->text() == "a wolf") {
                    name = true;
                    QCOMPARE(label->brush().color(), spawnConColor(Live::Con::Blue));
                }
        }
        QVERIFY(dot && name && ring);
    }
    void heightFilterClipsMapAndSpawns() {
        Fixture f;
        auto s = f.snapshot(); // Player Z 30.
        s.spawns[1].z = 46;
        QTemporaryDir directory;
        QFile file(directory.path() + "/testzone.txt");
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("L 0, 0, 30, 100, 0, 30, 255, 255, 255\n"
                   "L 0, 20, 60, 100, 20, 60, 255, 255, 255\n"
                   "L 0, 40, 0, 100, 40, 60, 255, 255, 255\n"
                   "L 0, 60, 60, 100, 60, 0, 255, 255, 255\n");
        file.close();
        MapView map;
        map.setMap(directory.path(), s.zone);
        map.setSnapshot(s, "wolf", {"PC", "NPC"}, true, false, true, 15, 15);
        QCOMPARE(map.visibleSpawns(), 1);
        for (auto *item : map.scene()->items()) {
            QVERIFY(!item->toolTip().contains("wolf"));
            if (auto *geometry = dynamic_cast<QGraphicsPathItem *>(item)) {
                const auto path = geometry->path();
                QCOMPARE(path.elementCount(), 6);
                QCOMPARE(path.elementAt(2).x, 25.0);
                QCOMPARE(path.elementAt(3).x, 75.0);
                QCOMPARE(path.elementAt(4).x, 25.0);
                QCOMPARE(path.elementAt(5).x, 75.0);
            }
        }
        s.spawns[1].z = 45; // Inclusive boundary.
        map.setSnapshot(s, {}, {"PC", "NPC"}, false, false, true, 15, 15);
        QCOMPARE(map.visibleSpawns(), 2);
        s.player.z = 60; // Filter follows vertical movement even when panned.
        map.follow = false;
        map.setSnapshot(s, {}, {"PC", "NPC"}, false, false, true, 10, 10);
        QCOMPARE(map.visibleSpawns(), 1);
        for (auto *item : map.scene()->items())
            if (auto *geometry = dynamic_cast<QGraphicsPathItem *>(item))
                QVERIFY(geometry->path().boundingRect().top() >= 20);
        map.setSnapshot(s, {}, {"PC", "NPC"}, false);
        QCOMPARE(map.visibleSpawns(), 2);
        for (auto *item : map.scene()->items())
            if (auto *geometry = dynamic_cast<QGraphicsPathItem *>(item))
                QCOMPARE(geometry->path().elementCount(), 8);
    }
    void spaceResumesFollowAndHeightSettingsPersist() {
        Fixture f;
        QTemporaryDir directory;
        QSettings().setValue("view/follow", false);
        {
            LiveWindow window(f.p, QString(TEST_PROFILE), directory.path(), false);
            window.show();
            PollResult result;
            result.snapshot = f.snapshot();
            result.snapshot.pid = 123;
            window.apply(result);
            window.activateWindow();
            window.map()->setFocus();
            QCoreApplication::processEvents();
            QVERIFY(!window.map()->follow);
            QTest::keyClick(window.map(), Qt::Key_Space);
            QTRY_VERIFY(window.map()->follow);
            QTest::keyClick(window.map(), Qt::Key_Space);
            QVERIFY(window.map()->follow); // Repeated Space keeps following.
            auto *view = window.menuBar()->actions().at(3)->menu();
            auto *height = view->actions().last()->menu();
            QVERIFY(height);
            height->actions().first()->trigger();
            QTimer::singleShot(0, [] {
                auto *dialog = qobject_cast<QInputDialog *>(QApplication::activeModalWidget());
                QVERIFY(dialog);
                dialog->setDoubleValue(12);
                dialog->accept();
            });
            height->actions().at(1)->trigger();
            window.close();
            QVERIFY(QSettings().value("filters/height").toBool());
            QCOMPARE(QSettings().value("filters/heightBelow").toDouble(), 12.0);
            QCOMPARE(QSettings().value("filters/heightAbove").toDouble(), 15.0);
        }
        LiveWindow restored(f.p, QString(TEST_PROFILE), directory.path(), false);
        auto *height = restored.menuBar()->actions().at(3)->menu()->actions().last()->menu();
        QVERIFY(height->actions().first()->isChecked());
        QVERIFY(height->actions().at(1)->text().contains("12"));
        QVERIFY(height->actions().at(2)->text().contains("15"));
    }
    void buildMismatch() {
        Fixture f;
        f.blocks[f.base + f.p.dateRva][0] = 'X';
        QVERIFY_EXCEPTION_THROWN(f.snapshot(), Live::Error);
    }
    void cyclicList() {
        Fixture f;
        Fixture::store(f.blocks[f.other], f.p.next, f.local);
        QVERIFY_EXCEPTION_THROWN(f.snapshot(), Live::Error);
    }
    void duplicateIds() {
        Fixture f;
        Fixture::store(f.blocks[f.other], f.p.id, quint32(1));
        QVERIFY_EXCEPTION_THROWN(f.snapshot(), Live::Error);
    }
    void invalidCoordinate() {
        Fixture f;
        Fixture::store(f.blocks[f.other], f.p.x, std::numeric_limits<float>::quiet_NaN());
        QVERIFY_EXCEPTION_THROWN(f.snapshot(), Live::Error);
    }
    void shortRead() {
        Fixture f;
        f.blocks.remove(f.other);
        QVERIFY_EXCEPTION_THROWN(f.snapshot(), Live::Error);
    }
    void emptyWorld() {
        Fixture f;
        f.pointer(f.base + f.p.playerRva, 0);
        QVERIFY_EXCEPTION_THROWN(f.snapshot(), Live::Error);
    }
    void zoneChangesWhileReading() {
        Fixture f;
        int zoneReads = 0;
        auto reader = [&](quint64 address, int n) {
            auto bytes = f.read(address, n);
            if (address == f.base + f.p.zoneRva && ++zoneReads > 1)
                bytes[0] = 'X';
            return bytes;
        };
        QVERIFY_EXCEPTION_THROWN(Live::readSnapshot(reader, f.base, f.p), Live::Error);
    }
    void internalEntitiesHiddenByDefault() {
        Fixture f;
        Fixture::store(f.blocks[f.other], f.p.targetable, quint8(0));
        std::memset(f.blocks[f.other].data() + f.p.displayName, 0, 64);
        std::memcpy(f.blocks[f.other].data() + f.p.displayName, "EWQStepAura", 11);
        auto s = f.snapshot();
        QCOMPARE(s.spawns.at(1).name, QString("EWQStepAura"));
        QVERIFY(!s.spawns.at(1).targetable);
        MapView map;
        map.setSnapshot(s, {}, QStringList{"PC", "NPC"}, false);
        QCOMPARE(map.visibleSpawns(), 1);
        map.setSnapshot(s, {}, QStringList{"PC", "NPC"}, false, true);
        QCOMPARE(map.visibleSpawns(), 2);
    }
    void invalidProfile() {
        QTemporaryDir d;
        QFile f(d.path() + "/bad.json");
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("{\"schema\":1}");
        f.close();
        QVERIFY_EXCEPTION_THROWN(Live::Profile::load(f.fileName()), Live::Error);
    }
    void viewSettingsSurviveRestart() {
        Fixture f;
        auto snapshot = f.snapshot();
        snapshot.pid = 123;
        PollResult result;
        result.snapshot = snapshot;
        QTemporaryDir directory;
        QSettings settings;
        settings.setValue("view/follow", true);
        settings.setValue("view/zoom", 0.5);
        settings.setValue("filters/names", true);
        settings.sync();
        QPointF savedCenter;
        {
            LiveWindow first(f.p, QString(TEST_PROFILE), directory.path(), false);
            first.show();
            first.apply(result);
            QCoreApplication::processEvents();
            QCOMPARE(first.map()->transform().m11(), 0.5);
            QWheelEvent wheel(QPointF(100, 100), QPointF(100, 100), QPoint(), QPoint(0, 120),
                              Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
            QApplication::sendEvent(first.map()->viewport(), &wheel);
            QTRY_COMPARE_WITH_TIMEOUT(QSettings().value("view/zoom").toDouble(), 0.6, 1500);
            QTest::mouseClick(first.map()->viewport(), Qt::LeftButton, Qt::NoModifier,
                              QPoint(100, 100));
            QTRY_VERIFY_WITH_TIMEOUT(!QSettings().value("view/follow").toBool(), 1500);
            first.map()->centerOn(QPointF(50, 60));
            first.close();
            savedCenter = QPointF(QSettings().value("view/centerX").toDouble(),
                                  QSettings().value("view/centerY").toDouble());
            QCOMPARE(QSettings().value("character").toString(), QString("Test Player"));
        }
        LiveWindow second(f.p, QString(TEST_PROFILE), directory.path(), false);
        second.show();
        second.apply(result);
        QCoreApplication::processEvents();
        QVERIFY(!second.map()->follow);
        QCOMPARE(second.map()->transform().m11(), 0.6);
        QVERIFY(second.menuBar()->actions().at(3)->menu()->actions().at(3)->isChecked());
        auto restoredCenter = second.map()->mapToScene(second.map()->viewport()->rect().center());
        QVERIFY(QLineF(restoredCenter, savedCenter).length() < 5);
        auto newZone = result;
        newZone.snapshot.zone = "anotherzone";
        second.apply(newZone);
        QCOMPARE(second.map()->transform().m11(), 0.6);
    }
    void invalidSavedZoomUsesSafeDefault() {
        QSettings().setValue("view/zoom", -42);
        MapView map;
        QCOMPARE(map.transform().m11(), 0.7);
    }
    void compactMapUi() {
        Fixture f;
        auto s = f.snapshot();
        s.pid = 123;
        QTemporaryDir d;
        QFile map(d.path() + "/testzone.txt");
        QVERIFY(map.open(QIODevice::WriteOnly));
        map.write("L -100, -100, 0, 100, 100, 0, 255, 255, 255\n");
        map.close();
        LiveWindow window(f.p, QString(TEST_PROFILE), d.path(), false);
        window.resize(1024, 600);
        window.show();
        PollResult r;
        r.snapshot = s;
        window.apply(r);
        QCoreApplication::processEvents();
        QCOMPARE(window.size(), QSize(1024, 600));
        QCOMPARE(window.centralWidget(), window.map());
        QVERIFY(window.findChildren<QDockWidget *>().isEmpty());
        QVERIFY(window.findChildren<QTableView *>().isEmpty());
        QVERIFY(window.statusBar()->currentMessage().startsWith("LIVE"));
        QVERIFY(window.map()->mapStatus().contains("1 map lines"));
        QVERIFY(window.map()->scene()->items().size() >= 4);
        QTimer::singleShot(0, [] {
            auto *dialog = qobject_cast<QInputDialog *>(QApplication::activeModalWidget());
            QVERIFY(dialog);
            dialog->setTextValue("wolf");
            dialog->accept();
        });
        window.menuBar()->actions().at(2)->menu()->actions().front()->trigger();
        bool namedMatch = false;
        for (auto *item : window.map()->scene()->items())
            if (auto *label = dynamic_cast<QGraphicsSimpleTextItem *>(item))
                namedMatch |= label->text() == "a wolf";
        QVERIFY(namedMatch);
        QVERIFY(!window.map()->follow);
        PollResult old = r;
        old.generation = 999;
        old.error = "stale result";
        window.apply(old);
        QVERIFY(window.statusBar()->currentMessage().startsWith("LIVE"));
        QVERIFY(!window.grab().isNull());
        PollResult failure;
        failure.error = "Client exited";
        window.apply(failure);
        QVERIFY(window.statusBar()->currentMessage().contains("DISCONNECTED"));
        QCOMPARE(window.map()->scene()->items().size(), 1);
    }
};
QTEST_MAIN(LiveTests)
#include "live_tests.moc"
