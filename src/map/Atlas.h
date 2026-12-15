#pragma once
#include "storage/Store.h"
#include <QGraphicsView>

class Atlas : public QGraphicsView {
    Store &db;
    int drag = -1;
    int pressedNode = -1;
    bool moved = false;
    bool layoutEditing = false;
    QPoint press;
    int hit(QPointF) const;
    void drawBackground(QPainter *, const QRectF &) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void contextMenuEvent(QContextMenuEvent *) override;
    void wheelEvent(QWheelEvent *) override;
    void resizeEvent(QResizeEvent *) override;

  public:
    QList<QPointF> draft;
    const QList<QPointF> &positions() const { return layoutEditing ? draft : db.positions; }
    explicit Atlas(Store &);
    QList<int> chosen;
    std::vector<int> active;
    int startNode = -1;
    int endNode = -1;
    int focusNode = -1;
    bool showRisk = false;
    std::function<void(int)> select, relocate, editRegion;
    void fit();
    void zoom(double);
    void setLayoutEditing(bool);
    void resetViewState();
};
