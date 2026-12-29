#include "Atlas.h"
#include "ui/Theme.h"
#include <QtWidgets>
#include <algorithm>
#include <cmath>

namespace {
constexpr qreal maximumScale = 4.0;
} // namespace

Atlas::Atlas(Records &store, QWidget *parent) : QGraphicsView(parent), db(store) {
    setScene(new QGraphicsScene(this));
    setSceneRect(terrainBounds);
    connect(&UiTheme::instance(), &UiTheme::changed, viewport(), qOverload<>(&QWidget::update));
    setViewportUpdateMode(FullViewportUpdate);
    setRenderHint(QPainter::Antialiasing);
    setRenderHint(QPainter::TextAntialiasing);
    setFrameShape(QFrame::NoFrame);
    setMouseTracking(true);
    setDragMode(ScrollHandDrag);
    setTransformationAnchor(AnchorUnderMouse);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setMinimumSize(420, 340);
    travel.setDuration(230);
    travel.setEasingCurve(QEasingCurve::OutCubic);
    // 定位目标以扣除浮动面板后的可用区域为中心。
    connect(&travel, &QVariantAnimation::valueChanged, this, [this](const QVariant &position) {
        auto offset = viewport()->rect().marginsRemoved(overlayMargins).center() - viewport()->rect().center();
        centerOn(position.toPointF() - QPointF(offset) / transform().m11());
    });
}

void Atlas::locate(int node) {
    if (node < 0 || node >= db.graph().vertexCount()) return;
    locatedRoad = -1;
    travel.stop();
    auto center = viewport()->rect().marginsRemoved(overlayMargins).center();
    auto start = mapToScene(center);
    if (transform().m11() < minimumScale * 1.6) {
        double factor = qMin(maximumScale, minimumScale * 1.6);
        setTransform(QTransform::fromScale(factor, factor));
        setDragMode(ScrollHandDrag);
        emit viewChanged();
    }
    travel.setStartValue(start);
    travel.setEndValue(db.position(node));
    travel.start();
}

// 适应完整布局范围，同时更新随窗口大小变化的最小缩放比例。
void Atlas::fit() {
    locatedRoad = -1;
    minimumScale = .2;
    frameArea(layoutBounds());
    minimumScale = transform().m11();
    setDragMode(NoDrag);
    emit viewChanged();
}

void Atlas::setOverlayMargins(const QMargins &margins) {
    if (overlayMargins == margins) return;
    overlayMargins = margins;
    fit();
}

// 调整窗口时重新计算最小倍率；已放大的视图尽量保留原中心和倍率。
void Atlas::resizeEvent(QResizeEvent *event) {
    bool preserve = !atMinimumZoom() && minimumScale > 0;
    auto center = mapToScene(viewport()->rect().marginsRemoved(overlayMargins).center());
    auto scale = transform().m11();
    QGraphicsView::resizeEvent(event);
    fit();
    if (preserve && scale > minimumScale) {
        zoom(scale / minimumScale);
        auto offset = viewport()->rect().marginsRemoved(overlayMargins).center() - viewport()->rect().center();
        centerOn(center - QPointF(offset) / scale);
    }
}

void Atlas::zoom(double factor) {
    travel.stop();
    if (minimumScale <= 0) fit();
    const qreal current = transform().m11();
    const qreal next = std::clamp(current * factor, minimumScale, maximumScale);
    if (next <= minimumScale + 1e-6) return fit();
    scale(next / current, next / current);
    setDragMode(atMinimumZoom() ? NoDrag : ScrollHandDrag);
    emit viewChanged();
}

bool Atlas::atMinimumZoom() const { return minimumScale > 0 && transform().m11() <= minimumScale + 1e-6; }

bool Atlas::atMaximumZoom() const { return minimumScale > 0 && transform().m11() >= maximumScale - 1e-6; }

int Atlas::roadIndex(int u, int v) const {
    for (int i = 0; i < displayRoads.size(); ++i) {
        const auto &r = displayRoads[i];
        if ((r.a == u && r.b == v) || (r.a == v && r.b == u)) return i;
    }
    return -1;
}

void Atlas::locateRoad(int index) {
    if (index < 0 || index >= displayRoads.size()) return;
    locatedRoad = index;
    frameArea(roadPath(index).boundingRect().adjusted(-80, -80, 80, 80));
    setDragMode(atMinimumZoom() ? NoDrag : ScrollHandDrag);
    emit viewChanged();
    viewport()->update();
}

// 使用可用视口尺寸计算包围盒所需倍率，限制在允许的缩放范围。
void Atlas::frameArea(const QRectF &bounds) {
    travel.stop();
    auto area = viewport()->rect().marginsRemoved(overlayMargins);
    auto scale = std::clamp(std::min(area.width() / bounds.width(), area.height() / bounds.height()),
                            minimumScale, maximumScale);
    setTransform(QTransform::fromScale(scale, scale));
    centerOn(bounds.center() - QPointF(area.center() - viewport()->rect().center()) / scale);
}

void Atlas::showPlan(const QList<int> &edges, int focus, QList<int> sites) {
    active = edges;
    winners = std::move(sites);
    if (winners.size() > 1) active.clear();
    focusNode = focus;
    clearPreview();
}

void Atlas::wheelEvent(QWheelEvent *event) {
    zoom(std::pow(1.0015, event->angleDelta().y()));
    event->accept();
}

// 命中范围包含顶点标记附近及实际绘制的标签区域。
int Atlas::hit(QPointF point) const {
    for (int i = db.graph().vertexCount() - 1; i >= 0; --i)
        if (QLineF(point, db.position(i)).length() * transform().m11() < 15 || (i < labels.size() && labels[i].contains(point)))
            return i;
    return -1;
}

// 由两端坐标构造显示曲线，绘制、定位与点击检测都复用此几何路径。
QPainterPath Atlas::roadPath(int index) const {
    const auto &road = displayRoads[index];
    auto a = db.position(road.a), b = db.position(road.b), d = b - a;
    const auto normal = QPointF(-d.y(), d.x()) / std::max(1., QLineF(a, b).length());
    const double bend = std::min(25., QLineF(a, b).length() * .12);
    const double k = std::sin(road.a * 5.9 + road.b * 2.78), l = std::cos(road.a * 1.2 - road.b * 4.66);
    auto pt = [&](double t, double offset) { return a + t * d + normal * offset * bend; };
    QPainterPath path(a);
    path.cubicTo(pt(.11, .43 * k), pt(.24, .68 * k), pt(.35, .62 * k));
    path.cubicTo(pt(.46, .56 * k), pt(.50, .83 * l), pt(.68, .66 * l));
    path.cubicTo(pt(.86, .49 * l), pt(.83, -.2 * k), b);
    return path;
}
void Atlas::mousePressEvent(QMouseEvent *event) {
    travel.stop();
    press = event->pos();
    QGraphicsView::mousePressEvent(event);
}

// 先按包围盒排除远处曲线，再分段近似比较点到曲线的距离。
int Atlas::roadAt(QPointF point) const {
    int best = -1;
    double distance = 9 / transform().m11();
    for (int i = 0; i < displayRoads.size(); ++i) {
        const auto path = roadPath(i);
        if (!path.controlPointRect().adjusted(-distance, -distance, distance, distance).contains(point)) continue;
        QPointF previous = path.pointAtPercent(0);
        constexpr int segments = 64;
        for (int j = 1; j <= segments; ++j) {
            const auto a = previous;
            previous = path.pointAtPercent(double(j) / segments);
            const auto v = previous - a;
            double t =
                std::clamp(QPointF::dotProduct(point - a, v) / qMax(1e-8, QPointF::dotProduct(v, v)), 0., 1.);
            double d = QLineF(point, a + t * v).length();
            if (d < distance) {
                best = i;
                distance = d;
            }
        }
    }
    return best;
}

// 右键标记仅在同步的菜单处理期间保留，处理结束立即清除。
void Atlas::contextMenuEvent(QContextMenuEvent *event) {
    auto point = mapToScene(event->pos());
    markedNode = hit(point);
    markedRoad = markedNode < 0 ? roadAt(point) : -1;
    viewport()->update();
    emit context(markedNode, markedRoad, point, event->globalPos());
    markedRoad = -1;
    markedNode = -1;
    viewport()->update();
}

void Atlas::mouseMoveEvent(QMouseEvent *event) {
    QPointF point = mapToScene(event->pos());
    int node = hit(point);
    QString tip;
    if (node >= 0) {
        tip = db.name(node) + QString("\n补给 %1 份\n相连道路 %2 条")
                                  .arg(db.graph().region(node).supply)
                                  .arg(db.graph().degree(node));
    } else if (int index = roadAt(point); index >= 0) {
        auto road = displayRoads[index];
        tip = QString("%1\n里程 %2 里\n危险值 %3")
                  .arg(db.roadName(road))
                  .arg(road.length)
                  .arg(road.risk);
    }
    setToolTip(tip);
    QGraphicsView::mouseMoveEvent(event);
    if (placing || source >= 0) viewport()->update();
    if (!event->buttons()) {
        viewport()->setCursor(placing || source >= 0 ? Qt::CrossCursor
                              : node >= 0            ? Qt::PointingHandCursor
                              : atMinimumZoom()      ? Qt::ArrowCursor
                                                     : Qt::OpenHandCursor);
    }
    if (hover != node) {
        hover = node;
        viewport()->update();
    }
}

void Atlas::leaveEvent(QEvent *event) {
    hover = -1;
    viewport()->update();
    QGraphicsView::leaveEvent(event);
}
// 只有未达到拖动阈值的左键操作才进入地图点选流程。
void Atlas::mouseReleaseEvent(QMouseEvent *event) {
    QGraphicsView::mouseReleaseEvent(event);
    if (event->button() != Qt::LeftButton ||
        (event->pos() - press).manhattanLength() >= QApplication::startDragDistance()) return;
    if (locatedRoad >= 0) {
        locatedRoad = -1;
        viewport()->update();
    }
    auto point = mapToScene(event->pos());
    int node = hit(point);
    if (placing)
        emit place(point);
    else if (node >= 0)
        emit select(node);
}

void Atlas::setSelection(int start, int end, const QList<int> &regions) {
    startNode = start;
    endNode = end;
    chosen = regions;
    viewport()->update();
}

void Atlas::setDisconnected(const QList<int> &regions) {
    disconnected = regions;
    viewport()->update();
}

void Atlas::setLayer(int value) {
    layer = value;
    viewport()->update();
}

void Atlas::clearPreview() {
    preview = locatedRoad = -1;
    viewport()->update();
}

void Atlas::previewRegion(int node) {
    preview = node;
    viewport()->update();
}

void Atlas::beginConnection(int node) {
    source = node;
    placing = false;
    viewport()->update();
}

void Atlas::beginPlacement() {
    source = -1;
    placing = true;
    viewport()->setCursor(Qt::CrossCursor);
    viewport()->update();
}

void Atlas::cancelEdit() {
    source = -1;
    placing = false;
    viewport()->unsetCursor();
    viewport()->update();
}
