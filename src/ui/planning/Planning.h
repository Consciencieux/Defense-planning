#pragma once
#include "PlanningMap.h"
#include "PlanningPanel.h"
#include "algorithms/Algorithms.h"
#include "ui/map/Atlas.h"
#include <QtWidgets>
#include <thread>

// 连接任务面板、地图与算法模块，统一管理查询、结果和回放。
class PlanningPage : public QWidget {
    Q_OBJECT
    Records &db;
    PlanningMap *map;
    Atlas *atlas;
    PlanningPanel *panel;
    QList<bool> candidates;
    PathResult route;
    ConstructionResult network;
    SiteResult camp;
    bool networkShown = false;
    QTimer timer;
    bool busy = false;
    Mode routeMode = Distance, previousRoute = Distance;
    int moving = -1;
    struct Move {
        int node;
        QPointF before, after;
    };
    // 移动记录保存前后坐标；cursor 将已执行记录与可重做记录分开。
    QList<Move> moves;
    int cursor = 0;
    std::jthread worker;

    PlanningTask task() const { return panel->task(); }
    Mode currentMode() const {
        return task() == PlanningTask::Roads ? Network : task() == PlanningTask::Sites ? SiteMode
                                                                                       : routeMode;
    }
    bool connecting() const { return atlas->editing(); }
    void selectRegion(int index);                            // 根据当前任务和编辑状态处理顶点点击。
    void locateSearchResult(int index, bool road);           // 定位搜索对象，不改变任务输入。
    void bindEditing();                                      // 连接地图编辑事件与移动撤销、重做快捷键。
    void finishRoad(int index);                              // 检查第二端点并打开道路编辑表单。
    void editRegion(int row, QPointF location = {});         // 编辑地域；row < 0 时在 location 新增。
    void editRoad(int row, int first = -1, int second = -1); // 编辑道路；row < 0 时以指定端点新增。
    bool removeMapRecord(int node, int road);                // 确认删除地图对象，成功保存时返回 true。
    bool moveRegion(int node, QPointF target);               // 调用业务接口保存位置并刷新地图。
    void placeAt(QPointF);                                   // 接收地图选点，完成新增或移动地域。
    void beginPlace(int);                                    // 进入放置状态，负下标表示新增地域。
    void connectFrom(int);                                   // 进入以指定顶点为首端点的连线状态。
    void compareSite(int);                                   // 显示指定候选方案的对比结果。
    void cancelConnection();                                 // 退出地图编辑并隐藏相关提示。
    void routeInputsChanged();
    void refresh(bool record);                   // 按当前任务及输入重新计算，record 控制是否记录结果。
    void showResult(QString error, bool record); // 显示计算结果或错误，并按需写入日志。
    void selectRoute(Mode);                      // 切换查询条件并更新显示。
    void startSupply(bool record);               // 在后台执行可取消的查询。
    bool hasResult() const;                      // 判断当前任务是否取得有效结果。
    QString siteNames(const QList<int> &) const;
    void render(int); // 显示指定回放帧，负下标表示最终结果。
    void step();      // 推进回放，末帧后退出回放。
    void pause();     // 停止自动回放并更新按钮状态。
    void logResult(); // 调用业务接口记录当前任务结果。
    void setMapHint(const QString &);
    void mapMenu(int, int, QPointF, QPoint); // 依据地图命中对象显示对应右键菜单。
    void resetMap(int removed = -1);         // 刷新地图与输入列表，清理旧下标相关状态。
    void resizeEvent(QResizeEvent *) override;

public:
    void cancelAction(); // 按当前状态取消编辑、回放、计算或搜索。
    explicit PlanningPage(Records &, QWidget *parent = nullptr);
};
