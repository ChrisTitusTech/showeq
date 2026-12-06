// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "memory.h"
#include <QElapsedTimer>
#include <QFutureWatcher>
#include <QGraphicsView>
#include <QMainWindow>
#include <QTimer>

QColor spawnConColor(Live::Con color);

class MapView : public QGraphicsView {
  public:
    MapView();
    void setMap(const QString &directory, const QString &zone);
    void setSnapshot(const Live::Snapshot &, const QString &search, const QStringList &types,
                     bool labels, bool showUntargetable = false,
                     bool heightFilter = false, double below = 15, double above = 15);
    void clearSpawns();
    void fitMap();
    void centerPlayer();
    void nextMatch();
    QString mapStatus() const { return m_mapStatus; }
    int visibleSpawns() const { return m_visibleSpawns; }
    bool follow = true;
    std::function<void()> userPan;
    std::function<void()> stateChanged;

  protected:
    void wheelEvent(QWheelEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;

  private:
    struct MapLine {
        QPointF from, to;
        double fromZ, toZ;
        QRgb color;
    };
    void rebuildGeometry(bool filtered, double low, double high);
    QGraphicsScene m_scene;
    QVector<MapLine> m_lines;
    QVector<QGraphicsItem *> m_geometry;
    bool m_geometryValid = false, m_geometryFiltered = false;
    double m_geometryLow = 0, m_geometryHigh = 0;
    QVector<QGraphicsItem *> m_markers;
    QVector<QPointF> m_matches;
    QPointF m_player;
    QString m_zone, m_directory, m_mapStatus;
    int m_match = 0;
    int m_visibleSpawns = 0;
    bool m_initial = true;
    bool m_restoreCenter = false;
    QPointF m_savedCenter;
    QString m_savedZone;
};
struct PollResult {
    QVector<Live::Process> processes;
    Live::Snapshot snapshot;
    QString error;
    int generation = -1;
};
class LiveWindow : public QMainWindow {
  public:
    LiveWindow(Live::Profile profile, QString profileFile, QString maps, bool startPolling = true);
    ~LiveWindow() override;
    void apply(const PollResult &);
    MapView *map() const { return m_map; }

  protected:
    void closeEvent(QCloseEvent *) override;

  private:
    void poll();
    void refreshMap();
    void buildMenus();
    void saveSettings();
    void queueSettings();
    Live::Profile m_profile;
    QString m_profileFile, m_maps, m_search, m_preferredCharacter;
    Live::Snapshot m_snapshot;
    MapView *m_map{};
    QMenu *m_characters{};
    QActionGroup *m_sessions{};
    QVector<QAction *> m_types;
    QAction *m_labels{};
    QAction *m_untargetable{};
    QAction *m_follow{};
    QAction *m_heightFilter{};
    double m_heightBelow = 15, m_heightAbove = 15;
    int m_generation = 0;
    int m_pid = 0;
    QFutureWatcher<PollResult> m_watcher;
    QTimer m_timer;
    QTimer m_saveTimer;
    QElapsedTimer m_age;
};
