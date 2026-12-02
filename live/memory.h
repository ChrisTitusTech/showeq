// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QVector>
#include <functional>
#include <stdexcept>

namespace Live {
struct Error : std::runtime_error {
    using std::runtime_error::runtime_error;
};
enum class Con : quint8 { Unknown, Grey, Green, LightBlue, Blue, White, Yellow, Red };
QString conName(Con color);
struct Profile {
    QString name, date, time;
    quint64 dateRva{}, timeRva{}, playerRva{}, managerRva{}, targetRva{}, zoneRva{};
    int first{}, next{}, id{}, nameOffset{}, displayName{}, type{}, level{}, x{}, y{}, z{},
        heading{}, hp{}, maxHp{}, owner{}, recordSize{};
    int targetable{}, rider{}, conLevels{};
    quint64 conTableRva{}, conInitializedRva{};
    static Profile load(const QString &path);
};
struct Spawn {
    quint32 id{}, owner{};
    bool targetable = false, mount = false;
    Con con = Con::Unknown;
    QString name, type;
    int level{};
    double x{}, y{}, z{}, heading{}, hpPercent{-1};
};
struct Snapshot {
    int pid{};
    QString character, zone, zoneLong;
    Spawn player;
    quint32 target{};
    QVector<Spawn> spawns;
};
using Reader = std::function<QByteArray(quint64, int)>;
Snapshot readSnapshot(const Reader &, quint64 base, const Profile &);
struct Process {
    int pid{};
    QString name, error;
    quint64 base{};
};
QVector<Process> discover(const Profile &);
Snapshot readProcess(const Process &, const Profile &);
} // namespace Live
