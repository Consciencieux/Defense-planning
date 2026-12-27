#pragma once
#include "storage/Store.h"
#include <QGraphicsView>
#include <QVariantAnimation>

class Atlas : public QGraphicsView {
    Store &db;
    int roadAt(QPointF) const;
    qreal minimumScale = 0;
    QMargins overlayMargins;
    QPoint press;
    QList<QRectF> labels;
    QVariantAnimation travel;
    int hover = -1;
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
    const QList<QPointF> &positions() const { return db.positions; }
    QList<int> winners, disconnected;
    int selectedRoad = -1;
    bool placing = false;
    std::function<void(QPointF)> place;
    std::function<void(int)> selectRoad;
    void locateRoad(int, bool highlight = true);
    explicit Atlas(Store &, QWidget *parent = nullptr);
    QList<int> chosen;
    std::vector<int> active;
    int startNode = -1;
    int endNode = -1;
    int focusNode = -1;
    int layer = 0, preview = -1;
    int markedRoad = -1, markedNode = -1, source = -1;
    std::function<void(int)> select;
    std::function<void()> viewChanged;
    std::function<void(int, int, QPointF, QPoint)> context;
    void fit();
    void locate(int);
    void setOverlayMargins(const QMargins &);
    void zoom(double);
    bool atMinimumZoom() const;
    bool atMaximumZoom() const;
};
