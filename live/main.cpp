// SPDX-License-Identifier: GPL-2.0-or-later
#include "viewer.h"
#include <QApplication>
#include <QCommandLineParser>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMessageBox>
#include <QSettings>
#include <QStandardPaths>
#include <QTextStream>
#include <memory>

int main(int argc, char **argv) {
    bool probe = false, cli = false;
    for (int i = 1; i < argc; ++i) {
        const QString arg = QString::fromLocal8Bit(argv[i]);
        if (arg == "--probe")
            probe = true;
        if (QStringList{"--probe", "--help", "-h", "--version", "-v"}.contains(arg))
            cli = true;
    }
    std::unique_ptr<QCoreApplication> app;
    if (cli)
        app = std::make_unique<QCoreApplication>(argc, argv);
    else
        app = std::make_unique<QApplication>(argc, argv);
    QCoreApplication::setApplicationName("showeq-live");
    QCoreApplication::setOrganizationName("ShowEQ");
    QCoreApplication::setApplicationVersion("1.0");
    QCommandLineParser parser;
    parser.setApplicationDescription("Native read-only Proton/Wine EQ memory map");
    parser.addHelpOption();
    parser.addVersionOption();
    QString defaultProfile = QString(SHOWEQ_DATA_DIR) + "/profiles/live-20261124.json";
    if (!QFileInfo::exists(defaultProfile))
        defaultProfile = QString(SHOWEQ_PROFILE_DIR) + "/live-20261124.json";
    QSettings settings;
    parser.addOption({"offsets", "Build-specific memory offset profile", "file",
                      settings.value("offsets", defaultProfile).toString()});
    parser.addOption(
        {"maps", "EverQuest text map folder", "directory",
         settings
             .value("maps", QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) +
                                "/showeq/maps")
             .toString()});
    parser.addOption({"probe", "Print read-only process and spawn summaries, then exit"});
    parser.process(*app);
    try {
        auto profile = Live::Profile::load(parser.value("offsets"));
        if (probe) {
            QJsonArray results;
            int valid = 0;
            for (const auto &p : Live::discover(profile)) {
                QJsonObject o{{"pid", p.pid}, {"character", p.name}};
                try {
                    auto s = Live::readProcess(p, profile);
                    o["zone"] = s.zone;
                    o["spawns"] = s.spawns.size();
                    int targetable = 0;
                    for (const auto &spawn : s.spawns)
                        if (spawn.targetable)
                            ++targetable;
                    o["targetable_spawns"] = targetable;
                    o["untargetable_spawns"] = s.spawns.size() - targetable;
                    o["player_id"] = int(s.player.id);
                    o["player_level"] = s.player.level;
                    int mounts = 0;
                    QJsonObject cons;
                    for (const auto &spawn : s.spawns) {
                        if (spawn.mount)
                            ++mounts;
                        auto name = Live::conName(spawn.con);
                        cons[name] = cons.value(name).toInt() + 1;
                    }
                    o["mounts_other"] = mounts;
                    o["con_counts"] = cons;
                    o["x"] = s.player.x;
                    o["y"] = s.player.y;
                    o["z"] = s.player.z;
                    ++valid;
                } catch (const Live::Error &e) {
                    o["error"] = e.what();
                }
                results.append(o);
            }
            QTextStream(stdout) << QJsonDocument(results).toJson();
            return valid ? 0 : 1;
        }
        QApplication::setStyle("Fusion");
        LiveWindow window(profile, parser.value("offsets"), parser.value("maps"));
        window.show();
        return app->exec();
    } catch (const Live::Error &e) {
        QTextStream(stderr) << e.what() << Qt::endl;
        if (!cli)
            QMessageBox::critical(nullptr, "ShowEQ Live startup failed",
                                  QString::fromUtf8(e.what()));
        return 1;
    }
}
