#pragma once
#include "storage/Store.h"
#include <QGraphicsView>
#include <QVariantAnimation>

// 地图视图保存显示和交互状态，业务数据由 Store 持有。
class Atlas : public QGraphicsView {
    Q_OBJECT
    struct RenderFrame;
    static constexpr QRect terrainBounds{-570, -320, 1900, 1280};
    Store &db;
    int roadAt(QPointF) const;
    qreal minimumScale = 0;
    QMargins overlayMargins;
    QPoint press;
    // 每帧将屏幕标注范围映射回地图坐标，供鼠标命中判断复用。
    Array<QRectF> labels;
    QVariantAnimation travel;
    void frameArea(const QRectF &bounds);
    // 临时交互标记：悬停和右击菜单目标不等同于计算结果。
    int hover = -1, markedRoad = -1, markedNode = -1;
    // 用于当前绘制的顶点标记与高亮边下标，不作为算法输入。
    Array<int> winners, active;
    int focusNode = -1;
    Array<int> chosen, disconnected;
    int startNode = -1, endNode = -1;
    // 搜索定位预览可取消，不创建新的道路选中业务状态。
    int locatedRoad = -1, preview = -1;
    int layer = 0, source = -1;
    bool placing = false;
    QPainterPath roadPath(int) const;
    void leaveEvent(QEvent *) override;
    int hit(QPointF) const;
    void drawBackground(QPainter *, const QRectF &) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void contextMenuEvent(QContextMenuEvent *) override;
    void wheelEvent(QWheelEvent *) override;
    void resizeEvent(QResizeEvent *) override;

public:
    static QRectF layoutBounds() { return {0, 0, 920, 610}; }
    const Array<QPointF> &positions() const { return db.positions; }
    void showPlan(const Array<int> &edges, int focus = -1, Array<int> sites = {});
    bool hasPlan() const { return !active.empty() || !winners.empty() || focusNode >= 0; }
    bool hasSelection() const { return startNode >= 0 || endNode >= 0 || !chosen.empty(); }
    bool hasPreview() const { return preview >= 0 || locatedRoad >= 0; }
    void clearPreview();
    void previewRegion(int);
    void setSelection(int start, int end, const Array<int> &regions);
    void setDisconnected(const Array<int> &regions);
    void setLayer(int);
    bool editing() const { return source >= 0 || placing; }
    int connectionSource() const { return source; }
    void beginConnection(int);
    void beginPlacement();
    void cancelEdit();
    void locateRoad(int);
    explicit Atlas(Store &, QWidget *parent = nullptr);
    void fit();
    void locate(int);
    void setOverlayMargins(const QMargins &);
    void zoom(double);
    bool atMinimumZoom() const;
    bool atMaximumZoom() const;

signals:
    void place(QPointF point);
    void select(int node);
    void viewChanged();
    void context(int node, int road, QPointF point, QPoint global);
};
