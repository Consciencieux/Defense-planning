#pragma once
#include "system/Records.h"
#include <QGraphicsView>
#include <QVariantAnimation>

// 地图视图保存显示和交互状态，业务数据由 Records 持有。
class Atlas : public QGraphicsView {
    Q_OBJECT
    struct RenderFrame;
    static constexpr QRect terrainBounds{-570, -320, 1900, 1280};
    Records &db;
    SeqList<Road> displayRoads;
    int roadAt(QPointF) const; // 返回地图坐标命中的道路下标，未命中返回 -1。
    qreal minimumScale = 0;
    QMargins overlayMargins;
    QPoint press;
    // 每帧将屏幕标注范围映射回地图坐标，供鼠标命中判断复用。
    QList<QRectF> labels;
    QVariantAnimation travel;
    void frameArea(const QRectF &bounds); // 按可用视口计算区域的居中位置和缩放倍率。
    // 临时交互标记：悬停和右击菜单目标不等同于计算结果。
    int hover = -1, markedRoad = -1, markedNode = -1;
    // 用于当前绘制的顶点标记与高亮边下标，不作为算法输入。
    QList<int> winners, active;
    int focusNode = -1;
    QList<int> chosen, disconnected;
    int startNode = -1, endNode = -1;
    // 搜索定位预览可取消，不创建新的道路选中业务状态。
    int locatedRoad = -1, preview = -1;
    int layer = 0, source = -1;
    bool placing = false;
    QPainterPath roadPath(int) const; // 返回当前道路的绘制曲线。
    void leaveEvent(QEvent *) override;
    int hit(QPointF) const; // 返回地图坐标命中的顶点下标，未命中返回 -1。
    void drawBackground(QPainter *, const QRectF &) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void contextMenuEvent(QContextMenuEvent *) override;
    void wheelEvent(QWheelEvent *) override;
    void resizeEvent(QResizeEvent *) override;

public:
    void refreshRoads() { displayRoads = db.roadsInOrder(); } // 从业务数据重建显示道路表。
    const SeqList<Road> &roads() const { return displayRoads; }
    int roadIndex(int u, int v) const; // 按两个端点查找显示道路下标，未找到返回 -1。
    static QRectF layoutBounds() { return {0, 0, 920, 610}; }
    void showPlan(const QList<int> &edges, int focus = -1, QList<int> sites = {}); // 更新地图的结果高亮和顶点标记。
    bool hasPlan() const { return !active.empty() || !winners.empty() || focusNode >= 0; }
    bool hasSelection() const { return startNode >= 0 || endNode >= 0 || !chosen.empty(); }
    bool hasPreview() const { return preview >= 0 || locatedRoad >= 0; }
    void clearPreview(); // 清除临时定位及预览标记。
    void previewRegion(int);
    void setSelection(int start, int end, const QList<int> &regions); // 更新输入端点和候选顶点标记。
    void setDisconnected(const QList<int> &regions);                  // 更新未连通地域的显示标记。
    void setLayer(int);                                               // 切换地图标注图层。
    bool editing() const { return source >= 0 || placing; }
    int connectionSource() const { return source; }
    void beginConnection(int); // 进入选取道路第二端点的交互状态。
    void beginPlacement();     // 进入地图选点状态。
    void cancelEdit();         // 结束当前连线或选点交互。
    void locateRoad(int);      // 定位显示道路并设置临时识别标记。
    explicit Atlas(Records &, QWidget *parent = nullptr);
    void fit();                               // 恢复全图视野并更新最小缩放倍率。
    void locate(int);                         // 将指定顶点移至可用视口中心。
    void setOverlayMargins(const QMargins &); // 设置浮动控件占用的视口边距。
    void zoom(double);                        // 按指定倍数缩放并限制在允许范围。
    bool atMinimumZoom() const;
    bool atMaximumZoom() const;

signals:
    void place(QPointF point);
    void select(int node);
    void viewChanged();
    void context(int node, int road, QPointF point, QPoint global);
};
