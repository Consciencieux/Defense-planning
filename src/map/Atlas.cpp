#include "Atlas.h"
#include "ui/Theme.h"
#include <QtWidgets>
#include <algorithm>
#include <cmath>

namespace {
constexpr qreal maximumScale = 4.0;
} // namespace

Atlas::Atlas(Store &store, QWidget *parent) : QGraphicsView(parent), db(store) {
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
    connect(&travel, &QVariantAnimation::valueChanged, this, [this](const QVariant &position) {
        auto offset = viewport()->rect().marginsRemoved(overlayMargins).center() - viewport()->rect().center();
        centerOn(position.toPointF() - QPointF(offset) / transform().m11());
    });
}

void Atlas::locate(int node) {
    if (node < 0 || node >= positions().size()) return;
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
    travel.setEndValue(positions()[node]);
    travel.start();
}

void Atlas::fit() {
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

void Atlas::locateRoad(int index, bool highlight) {
    if (index < 0 || index >= int(db.graph.roads.size())) return;
    selectedRoad = highlight ? index : -1;
    frameArea(roadPath(index).boundingRect().adjusted(-80, -80, 80, 80));
    setDragMode(atMinimumZoom() ? NoDrag : ScrollHandDrag);
    emit viewChanged();
    viewport()->update();
}

void Atlas::frameArea(const QRectF &bounds) {
    travel.stop();
    auto area = viewport()->rect().marginsRemoved(overlayMargins);
    auto scale = std::clamp(std::min(area.width() / bounds.width(), area.height() / bounds.height()),
                            minimumScale, maximumScale);
    setTransform(QTransform::fromScale(scale, scale));
    centerOn(bounds.center() - QPointF(area.center() - viewport()->rect().center()) / scale);
}

void Atlas::showPlan(const Array<int> &edges, int focus, Array<int> sites) {
    active = edges;
    winners = std::move(sites);
    if (winners.size() > 1) active.clear();
    focusNode = focus;
    preview = selectedRoad = -1;
    viewport()->update();
}

void Atlas::wheelEvent(QWheelEvent *event) {
    zoom(std::pow(1.0015, event->angleDelta().y()));
    event->accept();
}

int Atlas::hit(QPointF point) const {
    for (int i = positions().size() - 1; i >= 0; --i)
        if (QLineF(point, positions()[i]).length() * transform().m11() < 15 || (i < labels.size() && labels[i].contains(point)))
            return i;
    return -1;
}

QPainterPath Atlas::roadPath(int index) const {
    const auto &road = db.graph.roads[index];
    auto a = positions()[road.a], b = positions()[road.b], d = b - a;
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

int Atlas::roadAt(QPointF point) const {
    int best = -1;
    double distance = 9 / transform().m11();
    for (int i = 0; i < int(db.graph.roads.size()); ++i) {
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
                                  .arg(db.graph.regions[node].supply)
                                  .arg(db.graph.adj[node].size());
    } else if (int index = roadAt(point); index >= 0) {
        auto road = db.graph.roads[index];
        tip = QString("%1\n里程 %2 里\n危险值 %3")
                  .arg(db.roadName(road))
                  .arg(road.length)
                  .arg(road.risk);
    }
    setToolTip(tip);
    QGraphicsView::mouseMoveEvent(event);
    if (placing || source >= 0) viewport()->update();
    if (!event->buttons()) {
        bool clickable = !tip.isEmpty();
        viewport()->setCursor(placing || source >= 0 ? Qt::CrossCursor
                              : clickable            ? Qt::PointingHandCursor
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
void Atlas::mouseReleaseEvent(QMouseEvent *event) {
    QGraphicsView::mouseReleaseEvent(event);
    if (event->button() != Qt::LeftButton ||
        (event->pos() - press).manhattanLength() >= QApplication::startDragDistance()) return;
    auto point = mapToScene(event->pos());
    int node = hit(point);
    if (placing)
        emit place(point);
    else if (node >= 0)
        emit select(node);
    else if (int edge = roadAt(point); edge >= 0 && source < 0)
        emit selectRoad(edge);
}

void Atlas::setSelection(int start, int end, const Array<int> &regions) {
    startNode = start;
    endNode = end;
    chosen = regions;
    viewport()->update();
}

void Atlas::setDisconnected(const Array<int> &regions) {
    disconnected = regions;
    viewport()->update();
}

void Atlas::setLayer(int value) {
    layer = value;
    viewport()->update();
}

void Atlas::clearPreview() {
    preview = selectedRoad = -1;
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
