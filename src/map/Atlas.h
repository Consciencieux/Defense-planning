#pragma once
#include "storage/Store.h"
#include <QGraphicsView>
#include <QVariantAnimation>

class Atlas : public QGraphicsView {
    Q_OBJECT
    struct RenderFrame;
    static constexpr QRect terrainBounds{-570, -320, 1900, 1280};
    Store &db;
    int roadAt(QPointF) const;
    qreal minimumScale = 0;
    QMargins overlayMargins;
    QPoint press;
    Array<QRectF> labels;
    QVariantAnimation travel;
    void frameArea(const QRectF &bounds);
    int hover = -1, markedRoad = -1, markedNode = -1;
    Array<int> winners, active;
    int focusNode = -1;
    Array<int> chosen, disconnected;
    int startNode = -1, endNode = -1;
    int selectedRoad = -1, preview = -1;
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
    bool hasPreview() const { return selectedRoad >= 0 || preview >= 0; }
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
    void locateRoad(int, bool highlight = true);
    explicit Atlas(Store &, QWidget *parent = nullptr);
    void fit();
    void locate(int);
    void setOverlayMargins(const QMargins &);
    void zoom(double);
    bool atMinimumZoom() const;
    bool atMaximumZoom() const;

signals:
    void place(QPointF point);
    void selectRoad(int edge);
    void select(int node);
    void viewChanged();
    void context(int node, int road, QPointF point, QPoint global);
};
