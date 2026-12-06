// SPDX-License-Identifier: GPL-2.0-or-later
#include "viewer.h"
#include <QActionGroup>
#include <QCloseEvent>
#include <QFile>
#include <QFileDialog>
#include <QGraphicsEllipseItem>
#include <QGraphicsPolygonItem>
#include <QGraphicsScene>
#include <QGraphicsSimpleTextItem>
#include <QInputDialog>
#include <QMenuBar>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainterPath>
#include <QRegularExpression>
#include <QSettings>
#include <QShortcut>
#include <QStatusBar>
#include <QWheelEvent>
#include <QtConcurrent>
#include <cmath>

QColor spawnConColor(Live::Con color) {
    switch (color) {
    case Live::Con::Green:
        return QColor("#35d05b");
    case Live::Con::LightBlue:
        return QColor("#70d9ff");
    case Live::Con::Blue:
        return QColor("#4f7dff");
    case Live::Con::White:
        return QColor("#ffffff");
    case Live::Con::Yellow:
        return QColor("#ffe45c");
    case Live::Con::Red:
        return QColor("#ff5050");
    default:
        return QColor("#a4adb5");
    }
}
MapView::MapView() {
    setScene(&m_scene);
    setBackgroundBrush(QColor("#101820"));
    setRenderHint(QPainter::Antialiasing);
    setDragMode(ScrollHandDrag);
    setTransformationAnchor(AnchorUnderMouse);
    setResizeAnchor(AnchorViewCenter);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setFrameShape(QFrame::NoFrame);
    setObjectName("zoneMap");
    QSettings settings;
    double zoom = settings.value("view/zoom", 0.7).toDouble();
    if (!std::isfinite(zoom) || zoom < 0.000001 || zoom > 100)
        zoom = 0.7;
    scale(zoom, zoom);
    m_restoreCenter = settings.contains("view/center") ||
                      (settings.contains("view/centerX") && settings.contains("view/centerY"));
    m_savedCenter = settings.contains("view/centerX")
                        ? QPointF(settings.value("view/centerX").toDouble(),
                                  settings.value("view/centerY").toDouble())
                        : settings.value("view/center").toPointF();
    m_savedZone = settings.value("view/zone").toString();
    if (!std::isfinite(m_savedCenter.x()) || !std::isfinite(m_savedCenter.y()))
        m_restoreCenter = false;
}
void MapView::wheelEvent(QWheelEvent *e) {
    const double factor = e->angleDelta().y() > 0 ? 1.2 : 1 / 1.2;
    const double current = transform().m11();
    if (current * factor > 0.000001 && current * factor < 100)
        scale(factor, factor);
    e->accept();
    if (stateChanged)
        stateChanged();
}
void MapView::mousePressEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton && userPan)
        userPan();
    QGraphicsView::mousePressEvent(event);
}
void MapView::mouseReleaseEvent(QMouseEvent *event) {
    QGraphicsView::mouseReleaseEvent(event);
    if (stateChanged)
        stateChanged();
}
void MapView::clearSpawns() {
    for (auto *item : m_markers) {
        m_scene.removeItem(item);
        delete item;
    }
    m_visibleSpawns = 0;
    m_markers.clear();
    m_matches.clear();
}
void MapView::setMap(const QString &directory, const QString &zone) {
    if (m_zone == zone && m_directory == directory)
        return;
    clearSpawns();
    m_scene.clear();
    m_zone = zone;
    m_directory = directory;
    m_initial = true;
    m_lines.clear();
    m_geometry.clear();
    m_geometryValid = false;
    int lines = 0, files = 0;
    for (int layer = 0; layer <= 3; ++layer) {
        QFile f(directory + "/" + zone + (layer ? "_" + QString::number(layer) : "") + ".txt");
        if (!f.open(QIODevice::ReadOnly) || f.size() > 32 * 1024 * 1024)
            continue;
        ++files;
        while (!f.atEnd() && lines < 200000) {
            auto raw = f.readLine(16384);
            if (!raw.startsWith("L "))
                continue;
            const auto fields = QString::fromLatin1(raw.mid(2)).trimmed().split(',');
            if (fields.size() != 9)
                continue;
            QVector<double> v;
            bool valid = true;
            for (const auto &s : fields) {
                bool ok;
                double n = s.trimmed().toDouble(&ok);
                valid &= ok && std::isfinite(n) && std::abs(n) < 10000000;
                v.push_back(n);
            }
            if (!valid)
                continue;
            QColor color(qBound(0, int(v[6]), 255), qBound(0, int(v[7]), 255),
                         qBound(0, int(v[8]), 255));
            if (qGray(color.rgb()) < 70)
                color = QColor("#8c9ba5");
            m_lines.push_back({QPointF(v[0], v[1]), QPointF(v[3], v[4]),
                               v[2], v[5], color.rgb()});
            ++lines;
        }
    }
    rebuildGeometry(false, 0, 0);
    m_mapStatus = files ? QString("%1 map lines").arg(lines)
                        : "Map missing - choose map folder in Configuration";
    m_scene.setSceneRect(m_scene.itemsBoundingRect().adjusted(-2000, -2000, 2000, 2000));
}
void MapView::rebuildGeometry(bool filtered, double low, double high) {
    if (m_geometryValid && m_geometryFiltered == filtered &&
        (!filtered || (low == m_geometryLow && high == m_geometryHigh)))
        return;
    for (auto *item : m_geometry)
        delete item;
    m_geometry.clear();
    QHash<QRgb, QPainterPath> paths;
    for (const auto &line : m_lines) {
        double start = 0, end = 1;
        if (filtered) {
            const double dz = line.toZ - line.fromZ;
            if (dz == 0) {
                if (line.fromZ < low || line.fromZ > high)
                    continue;
            } else {
                const double a = (low - line.fromZ) / dz;
                const double b = (high - line.fromZ) / dz;
                start = qMax(0.0, qMin(a, b));
                end = qMin(1.0, qMax(a, b));
                if (start > end)
                    continue;
            }
        }
        auto &path = paths[line.color];
        path.moveTo(line.from + (line.to - line.from) * start);
        path.lineTo(line.from + (line.to - line.from) * end);
    }
    for (auto it = paths.cbegin(); it != paths.cend(); ++it) {
        QPen pen(QColor::fromRgb(it.key()));
        pen.setCosmetic(true);
        m_geometry.push_back(m_scene.addPath(it.value(), pen));
    }
    m_geometryValid = true;
    m_geometryFiltered = filtered;
    m_geometryLow = low;
    m_geometryHigh = high;
}
void MapView::setSnapshot(const Live::Snapshot &s, const QString &search, const QStringList &types,
                          bool labels, bool showUntargetable,
                          bool heightFilter, double below, double above) {
    clearSpawns();
    const double low = s.player.z - below, high = s.player.z + above;
    rebuildGeometry(heightFilter, low, high);
    m_player = QPointF(-s.player.x, -s.player.y);
    for (const auto &spawn : s.spawns) {
        const bool player = spawn.id == s.player.id, target = spawn.id == s.target;
        const bool match = !search.isEmpty() && spawn.name.contains(search, Qt::CaseInsensitive);
        if (!player && !types.contains(spawn.type))
            continue;
        if (!player && !spawn.targetable && !showUntargetable)
            continue;
        if (!player && heightFilter && (spawn.z < low || spawn.z > high))
            continue;
        ++m_visibleSpawns;
        const QPointF point(-spawn.x, -spawn.y);
        const QColor color = spawnConColor(spawn.con);
        QGraphicsItem *marker;
        if (player) {
            auto *arrow = new QGraphicsPolygonItem(
                QPolygonF{QPointF(0, -9), QPointF(6, 6), QPointF(0, 3), QPointF(-6, 6)});
            arrow->setBrush(color);
            arrow->setPen(QPen(Qt::black));
            arrow->setRotation(-spawn.heading);
            marker = arrow;
        } else {
            auto *dot = new QGraphicsEllipseItem(-3, -3, 6, 6);
            dot->setBrush(color);
            dot->setPen(QPen(target || match ? Qt::white : Qt::black));
            marker = dot;
        }
        marker->setFlag(QGraphicsItem::ItemIgnoresTransformations);
        marker->setPos(point);
        marker->setZValue(player ? 5 : 3);
        const double distance = std::hypot(spawn.x - s.player.x, spawn.y - s.player.y);
        marker->setToolTip(
            QString("%1\n%2 - Level %3 - ID %4\nHP %5 - Distance %6\nLoc Y %7, X %8, Z %9")
                .arg(spawn.name, spawn.type)
                .arg(spawn.level)
                .arg(spawn.id)
                .arg(spawn.hpPercent < 0 ? "unknown"
                                         : QString::number(spawn.hpPercent, 'f', 0) + "%")
                .arg(distance, 0, 'f', 0)
                .arg(spawn.y, 0, 'f', 1)
                .arg(spawn.x, 0, 'f', 1)
                .arg(spawn.z, 0, 'f', 1) +
            (spawn.targetable ? "" : "\nUntargetable"));
        if (target || match) {
            auto *ring = new QGraphicsEllipseItem(-7, -7, 14, 14);
            ring->setFlag(QGraphicsItem::ItemIgnoresTransformations);
            ring->setPos(point);
            ring->setZValue(4);
            ring->setPen(QPen(target ? QColor("#ffb454") : QColor("#ffff70"), 2));
            m_scene.addItem(ring);
            m_markers.push_back(ring);
        }
        marker->setToolTip(marker->toolTip() +
                           QString("\nCon: %1 (player level %2)")
                               .arg(Live::conName(spawn.con))
                               .arg(s.player.level) +
                           (spawn.mount ? "\nMount (Other)" : ""));
        m_scene.addItem(marker);
        m_markers.push_back(marker);
        if (match)
            m_matches.push_back(point);
        if (labels || player || target || match) {
            auto *label = new QGraphicsSimpleTextItem(spawn.name);
            label->setBrush(color);
            label->setFont(QFont("Sans", 9));
            label->setFlag(QGraphicsItem::ItemIgnoresTransformations);
            label->setPos(point);
            label->setTransform(QTransform::fromTranslate(8, player ? -18 : target ? 4 : -14));
            label->setZValue(6);
            label->setToolTip(marker->toolTip());
            m_scene.addItem(label);
            m_markers.push_back(label);
        }
    }
    if (m_initial) {
        centerOn(!follow && m_restoreCenter && m_zone == m_savedZone ? m_savedCenter : m_player);
        m_restoreCenter = false;
        m_initial = false;
    }
    if (follow)
        centerOn(m_player);
}
void MapView::fitMap() {
    fitInView(m_scene.itemsBoundingRect(), Qt::KeepAspectRatio);
    if (stateChanged)
        stateChanged();
}
void MapView::centerPlayer() {
    centerOn(m_player);
    if (stateChanged)
        stateChanged();
}
void MapView::nextMatch() {
    if (!m_matches.isEmpty()) {
        follow = false;
        centerOn(m_matches[m_match++ % m_matches.size()]);
        if (stateChanged)
            stateChanged();
    }
}
LiveWindow::LiveWindow(Live::Profile profile, QString profileFile, QString maps, bool startPolling)
    : m_profile(std::move(profile)), m_profileFile(std::move(profileFile)),
      m_maps(std::move(maps)) {
    setWindowTitle("ShowEQ Live - Memory Map");
    setObjectName("showeqLive");
    resize(1024, 600);
    setMinimumSize(640, 360);
    m_map = new MapView;
    setCentralWidget(m_map);
    QSettings initial;
    m_search = initial.value("search").toString();
    m_preferredCharacter = initial.value("character").toString();
    m_saveTimer.setSingleShot(true);
    m_saveTimer.setInterval(250);
    connect(&m_saveTimer, &QTimer::timeout, this, [this] { saveSettings(); });
    m_map->stateChanged = [this] { queueSettings(); };
    buildMenus();
    statusBar()->setSizeGripEnabled(false);
    statusBar()->showMessage("Searching for local Proton/Wine EQ clients...");
    QSettings settings;
    if (!settings.value("geometry").toByteArray().isEmpty())
        restoreGeometry(settings.value("geometry").toByteArray());
    connect(&m_watcher, &QFutureWatcher<PollResult>::finished, this,
            [this] { apply(m_watcher.result()); });
    connect(&m_timer, &QTimer::timeout, this, [this] { poll(); });
    if (startPolling) {
        m_timer.start(1000);
        poll();
    }
}
LiveWindow::~LiveWindow() {
    m_timer.stop();
    m_watcher.waitForFinished();
}
void LiveWindow::closeEvent(QCloseEvent *event) {
    saveSettings();

    QMainWindow::closeEvent(event);
}
void LiveWindow::buildMenus() {
    auto *file = menuBar()->addMenu("&File");
    file->addAction("Quit", QKeySequence::Quit, this, &QWidget::close);
    m_characters = menuBar()->addMenu("&Characters");
    m_sessions = new QActionGroup(this);
    m_sessions->setExclusive(true);
    auto *search = menuBar()->addMenu("&Search");
    search->addAction("Find spawn...", QKeySequence::Find, this, [this] {
        bool ok;
        auto text = QInputDialog::getText(
            this, "Find spawn", "Name contains (highlights all matches):", QLineEdit::Normal,
            m_search, &ok);
        if (ok) {
            m_search = text.trimmed();
            queueSettings();
            refreshMap();
            m_follow->setChecked(false);
            m_map->nextMatch();
        }
    });
    search->addAction("Next match", QKeySequence::FindNext, this, [this] {
        m_follow->setChecked(false);
        m_map->nextMatch();
    });
    search->addAction("Clear search", QKeySequence(Qt::Key_Escape), this, [this] {
        m_search.clear();
        refreshMap();
        queueSettings();
    });
    auto *view = menuBar()->addMenu("&View");
    m_follow = view->addAction("Follow player (Space)");
    auto *resumeFollow = new QShortcut(QKeySequence(Qt::Key_Space), this);
    connect(resumeFollow, &QShortcut::activated, this, [this] {
        m_follow->setChecked(true);
        m_map->centerPlayer();
    });
    m_follow->setCheckable(true);
    m_follow->setChecked(QSettings().value("view/follow", true).toBool());
    m_map->follow = m_follow->isChecked();
    m_map->userPan = [this] { m_follow->setChecked(false); };
    connect(m_follow, &QAction::toggled, this, [this](bool on) {
        m_map->follow = on;
        if (on)
            m_map->centerPlayer();
        queueSettings();
    });
    view->addAction("Center player", QKeySequence(Qt::Key_Home), this,
                    [this] { m_map->centerPlayer(); });
    view->addAction("Fit entire map", this, [this] {
        m_follow->setChecked(false);
        m_map->fitMap();
    });
    m_labels = view->addAction("Spawn names");
    m_labels->setCheckable(true);
    m_labels->setChecked(QSettings().value("filters/names", false).toBool());
    connect(m_labels, &QAction::toggled, this, [this] {
        refreshMap();
        queueSettings();
    });
    view->addSeparator();
    for (const auto &type : {"NPC", "PC", "Pet", "Corpse", "Other"}) {
        auto *a = view->addAction(type);
        a->setCheckable(true);
        a->setChecked(QSettings().value(QString("filters/") + type, true).toBool());
        m_types.push_back(a);
        connect(a, &QAction::toggled, this, [this] {
            refreshMap();
            queueSettings();
        });
    }
    m_untargetable = view->addAction("Untargetable / internal entities");
    m_untargetable->setCheckable(true);
    m_untargetable->setChecked(QSettings().value("filters/untargetable", false).toBool());
    connect(m_untargetable, &QAction::toggled, this, [this] {
        refreshMap();
        queueSettings();
    });
    view->addSeparator();
    auto *height = view->addMenu("Height filter");
    m_heightFilter = height->addAction("Limit to player height");
    m_heightFilter->setCheckable(true);
    m_heightFilter->setChecked(QSettings().value("filters/height", false).toBool());
    connect(m_heightFilter, &QAction::toggled, this, [this] {
        refreshMap();
        queueSettings();
    });
    auto addHeightDistance = [this, height](const QString &label, const QString &key,
                                          double &distance) {
        const double saved = QSettings().value(key, 15).toDouble();
        distance = std::isfinite(saved) && saved >= 0 && saved <= 10000 ? saved : 15;
        auto *action = height->addAction(QString("%1: %2...").arg(label).arg(distance));
        double *value = &distance;
        connect(action, &QAction::triggered, this, [this, action, label, value] {
            bool ok;
            const double selected = QInputDialog::getDouble(
                this, "Height filter", label + " player (Z units):", *value, 0, 10000, 1, &ok);
            if (ok) {
                *value = selected;
                action->setText(QString("%1: %2...").arg(label).arg(selected));
                refreshMap();
                queueSettings();
            }
        });
    };
    addHeightDistance("Below", "filters/heightBelow", m_heightBelow);
    addHeightDistance("Above", "filters/heightAbove", m_heightAbove);
    auto *config = menuBar()->addMenu("&Configuration");
    config->addAction("Map folder...", this, [this] {
        auto dir = QFileDialog::getExistingDirectory(this, "EQ map folder", m_maps);
        if (!dir.isEmpty()) {
            m_maps = dir;
            QSettings().setValue("maps", dir);
            m_map->setMap({}, {});
            refreshMap();
        }
    });
    config->addAction("Offset profile...", this, [this] {
        auto path = QFileDialog::getOpenFileName(this, "EQ offset profile", m_profileFile,
                                                 "Offset profiles (*.json)");
        if (path.isEmpty())
            return;
        try {
            m_profile = Live::Profile::load(path);
            ++m_generation;
            m_profileFile = path;
            QSettings().setValue("offsets", path);
            m_snapshot = {};
            m_map->clearSpawns();
            m_pid = 0;
            poll();
        } catch (const Live::Error &e) {
            QMessageBox::warning(this, "Invalid profile", e.what());
        }
    });
    config->addAction("Save settings now", this, [this] {
        saveSettings();
        statusBar()->showMessage("Settings saved", 2000);
    });
    auto *help = menuBar()->addMenu("&Help");
    help->addAction("About / connection details", this, [this] {
        QMessageBox::information(
            this, "ShowEQ Live",
            QString("Read-only Linux memory viewer for local Proton/Wine EQ clients.\nNo MQ, "
                    "server, injection, capture permissions, or gameplay commands.\n\nProfile: "
                    "%1\n%2\n\nDrag to pan; wheel to zoom. Hover markers for details.\nSearch "
                    "highlights matching spawn names.\nData refreshes once per second. Failed "
                    "reads clear the map markers.\nCon colors: Grey, Green, Light blue, Blue, "
                    "White, Yellow, Red, taken from the client table for your player level.\n"
                    "Player: arrow; target/search: orange/yellow rings. Mounts: Other.")
                .arg(m_profile.name, m_profileFile));
    });
}
void LiveWindow::poll() {
    if (m_watcher.isRunning()) {
        if (m_age.isValid() && m_age.elapsed() > 5000) {
            m_map->clearSpawns();
            statusBar()->showMessage("STALE - memory read has not completed; markers cleared");
        }
        return;
    }
    const auto profile = m_profile;
    const int selected = m_pid;
    const auto preferred = m_preferredCharacter;
    const int generation = m_generation;
    m_watcher.setFuture(QtConcurrent::run([profile, selected, generation, preferred] {
        PollResult r;
        r.generation = generation;
        r.processes = Live::discover(profile);
        int pid = selected;
        if (!pid)
            for (const auto &p : r.processes)
                if (p.error.isEmpty() && (preferred.isEmpty() || p.name == preferred)) {
                    pid = p.pid;
                    break;
                }
        for (const auto &p : r.processes)
            if (p.pid == pid) {
                try {
                    r.snapshot = Live::readProcess(p, profile);
                } catch (const Live::Error &e) {
                    r.error = e.what();
                }
                break;
            }
        if (!r.snapshot.pid && r.error.isEmpty())
            r.error = r.processes.isEmpty()
                          ? "No EQ clients found"
                          : "Choose an available character; see Characters menu for errors";
        return r;
    }));
}
void LiveWindow::apply(const PollResult &r) {
    if (r.generation >= 0 && r.generation != m_generation)
        return;
    if (!m_characters->isVisible()) {
        for (auto *a : m_sessions->actions()) {
            m_characters->removeAction(a);
            delete a;
        }
        for (const auto &p : r.processes) {
            auto *a = m_characters->addAction(QString("%1 - PID %2%3")
                                                  .arg(p.name.isEmpty() ? "EQ client" : p.name)
                                                  .arg(p.pid)
                                                  .arg(p.error.isEmpty() ? "" : " - " + p.error));
            a->setCheckable(true);
            a->setChecked(p.pid == m_pid || (!m_pid && p.pid == r.snapshot.pid));
            m_sessions->addAction(a);
            connect(a, &QAction::triggered, this, [this, p] {
                ++m_generation;
                m_pid = p.pid;
                m_preferredCharacter = p.name;
                queueSettings();
                m_snapshot = {};
                m_map->clearSpawns();
                statusBar()->showMessage("Switching character...");
                poll();
            });
        }
    }
    if (m_pid && r.snapshot.pid && r.snapshot.pid != m_pid)
        return;
    if (!r.error.isEmpty()) {
        m_snapshot = {};
        m_map->clearSpawns();
        statusBar()->showMessage("DISCONNECTED - " + r.error);
        return;
    }
    m_snapshot = r.snapshot;
    m_pid = r.snapshot.pid;
    if (m_preferredCharacter != r.snapshot.character) {
        m_preferredCharacter = r.snapshot.character;
        queueSettings();
    }
    m_age.restart();
    refreshMap();
}
void LiveWindow::refreshMap() {
    if (!m_snapshot.pid)
        return;
    QStringList types;
    for (auto *a : m_types)
        if (a->isChecked())
            types << a->text();
    m_map->setMap(m_maps, m_snapshot.zone);
    m_map->setSnapshot(m_snapshot, m_search, types, m_labels->isChecked(),
                       m_untargetable->isChecked(), m_heightFilter->isChecked(),
                       m_heightBelow, m_heightAbove);
    statusBar()->showMessage(
        QString("LIVE | %1 | %2 | %3 visible / %4 memory | %5")
            .arg(QString("%1 (L%2)").arg(m_snapshot.character).arg(m_snapshot.player.level),
                 m_snapshot.zoneLong.isEmpty() ? m_snapshot.zone : m_snapshot.zoneLong)
            .arg(m_map->visibleSpawns())
            .arg(m_snapshot.spawns.size())
            .arg(m_map->mapStatus() +
                 (m_heightFilter->isChecked()
                      ? QString(" | Z %1 to %2").arg(m_snapshot.player.z - m_heightBelow, 0, 'f', 1)
                            .arg(m_snapshot.player.z + m_heightAbove, 0, 'f', 1)
                      : QString())));
}

void LiveWindow::queueSettings() { m_saveTimer.start(); }
void LiveWindow::saveSettings() {
    QSettings settings;
    settings.setValue("geometry", saveGeometry());
    settings.setValue("view/follow", m_follow->isChecked());
    settings.setValue("view/zoom", m_map->transform().m11());
    if (m_snapshot.pid) {
        settings.setValue("view/zone", m_snapshot.zone);
        const auto center = m_map->mapToScene(m_map->viewport()->rect().center());
        settings.setValue("view/centerX", center.x());
        settings.setValue("view/centerY", center.y());
    }
    settings.setValue("filters/height", m_heightFilter->isChecked());
    settings.setValue("filters/heightBelow", m_heightBelow);
    settings.setValue("filters/heightAbove", m_heightAbove);
    settings.setValue("filters/names", m_labels->isChecked());
    settings.setValue("filters/untargetable", m_untargetable->isChecked());
    for (auto *action : m_types)
        settings.setValue("filters/" + action->text(), action->isChecked());
    settings.setValue("character", m_preferredCharacter);
    settings.setValue("search", m_search);
    settings.sync();
}
