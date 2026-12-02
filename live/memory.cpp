// SPDX-License-Identifier: GPL-2.0-or-later
#include "memory.h"
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QSet>
#include <QtEndian>
#include <cerrno>
#include <cmath>
#include <cstring>
#include <limits>

#if Q_BYTE_ORDER != Q_LITTLE_ENDIAN
#error "ShowEQ memory profiles require a little-endian host"
#endif
static_assert(sizeof(void *) == 8, "ShowEQ memory profiles require a 64-bit host");
static_assert(sizeof(float) == 4 && std::numeric_limits<float>::is_iec559,
              "EQ coordinates require IEEE-754 floats");
#include <fcntl.h>
#include <unistd.h>

namespace Live {
QString conName(Con color) {
    switch (color) {
    case Con::Grey:
        return "Grey";
    case Con::Green:
        return "Green";
    case Con::LightBlue:
        return "Light blue";
    case Con::Blue:
        return "Blue";
    case Con::White:
        return "White";
    case Con::Yellow:
        return "Yellow";
    case Con::Red:
        return "Red";
    default:
        return "Unknown";
    }
}

static quint64 number(const QJsonObject &o, const char *key, quint64 maximum) {
    const auto v = o.value(key);
    bool ok = false;
    quint64 n = v.isString() ? v.toString().toULongLong(&ok, 0) : 0;
    if (!ok || n > maximum)
        throw Error(QString("Invalid offset: %1").arg(key).toStdString());
    return n;
}
Profile Profile::load(const QString &path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly) || f.size() > 65536)
        throw Error("Cannot read offset profile");
    QJsonParseError error;
    auto doc = QJsonDocument::fromJson(f.readAll(), &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject())
        throw Error("Invalid profile JSON");
    auto o = doc.object();
    if (o.value("schema").toInt() != 1)
        throw Error("Unsupported offset profile schema");
    Profile p;
    p.name = o.value("name").toString();
    p.date = o.value("build_date").toString();
    p.time = o.value("build_time").toString();
    if (p.date.size() != 11 || p.time.size() != 8 || p.name.isEmpty())
        throw Error("Profile must identify the exact EQ build date and time");
    auto g = o.value("globals").toObject(), s = o.value("spawn").toObject();
    p.dateRva = number(g, "build_date", 0x40000000);
    p.timeRva = number(g, "build_time", 0x40000000);
    p.playerRva = number(g, "local_player", 0x40000000);
    p.managerRva = number(g, "spawn_manager", 0x40000000);
    p.targetRva = number(g, "target", 0x40000000);
    p.zoneRva = number(g, "zone", 0x40000000);
    p.first = int(number(g, "first_spawn", 4096));
    p.conTableRva = number(g, "con_table", 0x40000000);
    p.conInitializedRva = number(g, "con_initialized", 0x40000000);
    p.conLevels = int(number(g, "con_levels", 512));
    if (p.conLevels < 2)
        throw Error("Invalid con table dimensions");
    const auto field = [&](const char *key) { return int(number(s, key, 16384)); };
    p.next = field("next");
    p.id = field("id");
    p.nameOffset = field("name");
    p.displayName = field("display_name");
    p.type = field("type");
    p.level = field("level");
    p.x = field("x");
    p.y = field("y");
    p.z = field("z");
    p.heading = field("heading");
    p.hp = field("hp");
    p.maxHp = field("max_hp");
    p.owner = field("owner");
    p.targetable = field("targetable");
    p.rider = field("rider");
    p.recordSize = qMax(qMax(p.nameOffset + 64, p.displayName + 64), qMax(p.hp + 8, p.maxHp + 8));
    for (int off :
         {p.next, p.id, p.type, p.level, p.x, p.y, p.z, p.heading, p.owner, p.targetable, p.rider})
        p.recordSize = qMax(p.recordSize, off + 8);
    return p;
}
static void pointer(quint64 p) {
    if (p < 65536 || p > 0x00007fffffffffffULL || p % 8)
        throw Error("Invalid or changing game pointer");
}
static QByteArray exact(const Reader &r, quint64 address, int n) {
    if (address > 0x00007fffffffffffULL - quint64(n))
        throw Error("Invalid memory range");
    auto b = r(address, n);
    if (b.size() != n)
        throw Error("Short process read; client may be zoning or exiting");
    return b;
}
template <typename T> static T scalar(const QByteArray &b, int off) {
    if (off < 0 || off + int(sizeof(T)) > b.size())
        throw Error("Offset exceeds record bounds");
    T v;
    std::memcpy(&v, b.constData() + off, sizeof(T));
    return v;
}
static quint64 ptr(const Reader &r, quint64 at) {
    return qFromLittleEndian<quint64>(exact(r, at, 8).constData());
}
static QString text(const QByteArray &b, int at, int n) {
    auto bytes = b.mid(at, n);
    auto end = bytes.indexOf('\0');
    if (end < 0)
        throw Error("Unterminated game string; offset profile may be wrong");
    bytes.truncate(end);
    for (char c : bytes)
        if (quint8(c) < 32)
            throw Error("Invalid game string");
    return QString::fromLatin1(bytes);
}
static Spawn spawn(const QByteArray &b, const Profile &p) {
    Spawn s;
    s.id = scalar<quint32>(b, p.id);
    s.owner = scalar<quint32>(b, p.owner);
    s.name = text(b, p.displayName, 64);
    if (s.name.isEmpty())
        s.name = text(b, p.nameOffset, 64);
    s.level = scalar<quint8>(b, p.level);
    const auto targetable = scalar<quint8>(b, p.targetable);
    if (targetable > 1)
        throw Error("Invalid targetable flag; check offset profile");
    s.targetable = targetable != 0;
    const auto t = scalar<quint8>(b, p.type);
    s.type = t == 0 ? "PC" : t == 1 ? "NPC" : t == 2 ? "Corpse" : "Other";
    s.mount = t == 1 && (scalar<quint64>(b, p.rider) != 0 || s.name.endsWith("`s Mount") ||
                         s.name.endsWith("'s Mount"));
    if (s.mount)
        s.type = "Other";
    else if (s.owner && t == 1)
        s.type = "Pet";
    s.x = scalar<float>(b, p.x);
    s.y = scalar<float>(b, p.y);
    s.z = scalar<float>(b, p.z);
    s.heading = scalar<float>(b, p.heading) * 360.0 / 512.0;
    if (!s.id || s.name.isEmpty() || s.level > 150)
        throw Error("Invalid spawn identity; check the offset profile");
    for (double n : {s.x, s.y, s.z, s.heading})
        if (!std::isfinite(n) || std::abs(n) > 10000000)
            throw Error("Invalid spawn coordinates");
    auto hp = scalar<qint64>(b, p.hp), max = scalar<qint64>(b, p.maxHp);
    if (max > 0 && hp >= 0 && hp <= max && max < 1000000000000000LL)
        s.hpPercent = 100.0 * double(hp) / double(max);
    return s;
}
Snapshot readSnapshot(const Reader &r, quint64 base, const Profile &p) {
    if (exact(r, base, 2) != "MZ")
        throw Error("EQ image header is missing");
    if (text(exact(r, base + p.dateRva, 16), 0, 16) != p.date ||
        text(exact(r, base + p.timeRva, 12), 0, 12) != p.time)
        throw Error("EQ build does not match this offset profile; update offsets");
    auto local = ptr(r, base + p.playerRva), manager = ptr(r, base + p.managerRva);
    if (!local || !manager)
        throw Error("Character not in world or zoning");
    pointer(local);
    pointer(manager);
    Snapshot out;
    out.player = spawn(exact(r, local, p.recordSize), p);
    out.character = out.player.name;
    if (scalar<quint8>(exact(r, base + p.conInitializedRva, 1), 0) != 1)
        throw Error("Client con table is not initialized");
    QByteArray conRow;
    if (out.player.level < p.conLevels) {
        conRow =
            exact(r, base + p.conTableRva + quint64(out.player.level) * p.conLevels, p.conLevels);
        for (auto entry : conRow)
            if (quint8(entry) < 1 || quint8(entry) > 7)
                throw Error("Invalid client con table");
    }
    const auto con = [&](int level) {
        if (level >= p.conLevels)
            return Con::Red;
        if (out.player.level >= p.conLevels)
            return Con::Grey;
        return static_cast<Con>(quint8(conRow.at(level)));
    };
    out.player.con = con(out.player.level);
    const auto zoneBytes = exact(r, base + p.zoneRva, 256);
    out.zone = text(zoneBytes, 0, 128);
    out.zoneLong = text(zoneBytes, 128, 128);
    for (QChar c : out.zone)
        if (!(c.isLetterOrNumber() || c == '_'))
            throw Error("Invalid zone name");
    if (out.zone.isEmpty())
        throw Error("Zone is not available");
    auto target = ptr(r, base + p.targetRva);
    if (target) {
        pointer(target);
        out.target = scalar<quint32>(exact(r, target + p.id, 4), 0);
    }
    QSet<quint64> seen;
    QSet<quint32> ids;
    auto node = ptr(r, manager + p.first);
    while (node) {
        pointer(node);
        if (seen.contains(node) || seen.size() >= 20000)
            throw Error("Spawn list cycle or limit reached; snapshot discarded");
        seen.insert(node);
        auto b = exact(r, node, p.recordSize);
        auto s = spawn(b, p);
        s.con = con(s.level);
        if (ids.contains(s.id))
            throw Error("Spawn list changed while reading; retrying");
        ids.insert(s.id);
        out.spawns.push_back(s);
        node = scalar<quint64>(b, p.next);
    }
    if (ptr(r, base + p.playerRva) != local || ptr(r, base + p.managerRva) != manager ||
        exact(r, base + p.zoneRva, 256) != zoneBytes ||
        scalar<quint32>(exact(r, local + p.id, 4), 0) != out.player.id ||
        scalar<quint8>(exact(r, local + p.level, 1), 0) != out.player.level)
        throw Error("Zone changed while reading; snapshot discarded");
    if (!ids.contains(out.player.id))
        throw Error("Player missing from spawn list; retrying");
    return out;
}
class Memory {
    int fd = -1;

  public:
    explicit Memory(int pid) {
        fd = ::open(qPrintable(QString("/proc/%1/mem").arg(pid)), O_RDONLY | O_CLOEXEC);
        if (fd < 0)
            throw Error(QString("Cannot read process memory: %1")
                            .arg(QString::fromLocal8Bit(strerror(errno)))
                            .toStdString());
    }
    Memory(const Memory &) = delete;
    Memory &operator=(const Memory &) = delete;
    ~Memory() {
        if (fd >= 0)
            ::close(fd);
    }
    QByteArray read(quint64 address, int n) const {
        QByteArray b(n, Qt::Uninitialized);
        auto got = ::pread(fd, b.data(), size_t(n), off_t(address));
        if (got != n)
            throw Error("Process memory became unreadable; retrying");
        return b;
    }
};
static quint64 imageBase(int pid) {
    QFile f(QString("/proc/%1/maps").arg(pid));
    if (!f.open(QIODevice::ReadOnly))
        throw Error("Cannot inspect process mappings");
    for (const auto &line : f.readAll().split('\n')) {
        auto fields = line.simplified().split(' ');
        if (fields.size() >= 6 && fields[2] == "00000000" &&
            fields.last().endsWith("/eqgame.exe")) {
            bool ok;
            auto base = fields[0].split('-')[0].toULongLong(&ok, 16);
            if (ok)
                return base;
        }
    }
    throw Error("EQ executable mapping not found");
}
QVector<Process> discover(const Profile &p) {
    QVector<Process> out;
    for (const auto &entry : QDir("/proc").entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        bool ok;
        int pid = entry.toInt(&ok);
        if (!ok)
            continue;
        QFile comm("/proc/" + entry + "/comm");
        if (!comm.open(QIODevice::ReadOnly) || comm.readAll().trimmed() != "eqgame.exe")
            continue;
        Process process;
        process.pid = pid;
        try {
            process.base = imageBase(pid);
            Memory m(pid);
            Reader r = [&](quint64 a, int n) { return m.read(a, n); };
            if (text(exact(r, process.base + p.dateRva, 16), 0, 16) != p.date ||
                text(exact(r, process.base + p.timeRva, 12), 0, 12) != p.time)
                throw Error("Build mismatch");
            auto local = ptr(r, process.base + p.playerRva);
            pointer(local);
            process.name = spawn(exact(r, local, p.recordSize), p).name;
        } catch (const Error &e) {
            process.error = QString::fromUtf8(e.what());
        }
        out.push_back(process);
    }
    return out;
}
Snapshot readProcess(const Process &process, const Profile &p) {
    // Re-discover the mapping on every poll so cached addresses never survive a restart.
    auto base = imageBase(process.pid);
    Memory m(process.pid);
    auto out = readSnapshot([&](quint64 a, int n) { return m.read(a, n); }, base, p);
    out.pid = process.pid;
    return out;
}
} // namespace Live
