#pragma once
#include "algorithms/Plan.h"
#include "map/Atlas.h"
#include "PlanningPanel.h"
#include "PlanningMap.h"
#include <QtWidgets>
#include <thread>

// 连接任务面板、地图与算法模块，统一管理查询、结果和回放。
class PlanningPage : public QWidget {
    Q_OBJECT
    Store &db;
    PlanningMap *map;
    Atlas *atlas;
    PlanningPanel *panel;
    Array<bool> candidates;
    // 按 Mode 下标缓存各类结果，输入或拓扑变化时使相关缓存失效。
    Result answers[5];
    QTimer timer;
    bool busy = false;
    Mode routeMode = Distance, previousRoute = Distance;
    int moving = -1;
    struct Move {
        int node;
        QPointF before, after;
    };
    // 移动记录保存前后坐标；cursor 将已执行记录与可重做记录分开。
    Array<Move> moves;
    int cursor = 0;
    std::jthread worker;

    PlanningTask task() const { return panel->task(); }
    Mode currentMode() const {
        return task() == PlanningTask::Roads ? Network : task() == PlanningTask::Sites ? Site : routeMode;
    }
    bool connecting() const { return atlas->editing(); }
    void selectRegion(int index);
    void locateSearchResult(int index, bool road);
    void bindEditing();
    void finishRoad(int index);
    bool editRegion(int row, QPointF location = {});
    bool editRoad(int row, int first = -1, int second = -1);
    bool removeMapRecord(int node, int road);
    bool moveRegion(int node, QPointF target);
    void placeAt(QPointF);
    void beginPlace(int);
    void connectFrom(int);
    void clearRoutes();
    void compareSite(int);
    void cancelConnection();
    void routeInputsChanged();
    void refresh(bool record);
    void showResult(QString error, bool record);
    void selectRoute(Mode);
    void startSupply(bool record);
    QString siteNames(const Array<int> &) const;
    void render(int);
    void step();
    void pause();
    void logResult();
    void setMapHint(const QString &);
    void mapMenu(int, int, QPointF, QPoint);
    void resetMap(int removed = -1);
    void resizeEvent(QResizeEvent *) override;

public:
    void cancelAction();
    explicit PlanningPage(Store &, QWidget *parent = nullptr);
};
