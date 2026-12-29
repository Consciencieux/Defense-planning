#include "Atlas.h"
#include "ui/Theme.h"
#include <QtWidgets>
#include <algorithm>
#include <cmath>

namespace {
constexpr qreal maximumScale = 4.0;
constexpr QRect terrainBounds(-570, -320, 1900, 1280);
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

void Atlas::drawBackground(QPainter *painter, const QRectF &area) {
    auto &p = *painter;
    const bool dark = UiTheme::instance().dark();
    const bool showSupply = layer == 3;
    const auto &c = UiTheme::instance().palette();
    static const QImage lightMap(":/resources/terrain/light.png"), darkMap(":/resources/terrain/dark.png");
    p.save();
    p.fillRect(area, dark ? QColor("#272c36") : QColor("#f5f3eb"));
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.drawImage(terrainBounds.topLeft(), dark ? darkMap : lightMap);
    p.restore();
    const QColor ink(dark ? "#dce4ee" : "#475260"), halo(dark ? "#202731" : "#fffefa");
    const QColor primary = c.startMarker;
    const QColor edge(dark ? "#414956" : "#d3cfc0"), road(dark ? "#555f6e" : "#fffefd");
    const auto scale = transform().m11();
    p.save();
    const auto world = p.worldTransform();
    p.resetTransform();
    auto xy = [&](int i) { return world.map(positions()[i]); };
    auto stroke = [&](const QPainterPath &path, QColor color, qreal width) {
        p.strokePath(path, QPen(color, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    };
    Array<QPainterPath> lines;
    Array<bool> stops(positions().size());
    for (int i = 0; i < int(db.graph.roads.size()); ++i) {
        lines.push_back(world.map(roadPath(i)));
        stroke(lines.back(), edge, 5);
    }
    for (const auto &line : lines)
        stroke(line, road, 3.3);
    for (int index : active) {
        const auto &r = db.graph.roads[index];
        stops[r.a] = stops[r.b] = true;
        stroke(lines[index], dark ? "#164b91" : "#0057da", 8);
    }
    for (int index : active)
        stroke(lines[index], primary, 5.5);
    if (selectedRoad >= 0 && selectedRoad < lines.size()) stroke(lines[selectedRoad], c.endMarker, 7);
    if (markedRoad >= 0 && markedRoad < lines.size()) stroke(lines[markedRoad], c.endMarker, 7);
    if ((placing || source >= 0) && viewport()->underMouse()) {
        QPoint cursor = viewport()->mapFromGlobal(QCursor::pos());
        p.setPen(QPen(primary, 2, Qt::DashLine));
        if (source >= 0) p.drawLine(xy(source), QPointF(cursor));
        p.drawEllipse(cursor, 9, 9);
    }

    // Place type in screen space so zooming reveals detail without magnifying labels.
    p.setRenderHint(QPainter::TextAntialiasing, true);
    auto text = [&](QPointF center, const QString &title, const QFont &font, const QColor &color) {
        const QFontMetricsF metrics(font);
        const QPointF baseline(center.x() - metrics.horizontalAdvance(title) / 2,
                               center.y() + (metrics.ascent() - metrics.descent()) / 2);
        const QPointF offsets[] = {{1.5, 0}, {-1.5, 0}, {0, 1.5}, {0, -1.5}, {1.1, 1.1}, {-1.1, 1.1}, {1.1, -1.1}, {-1.1, -1.1}};
        p.setFont(font);
        p.setPen(QPen(halo, 0));
        for (const auto &offset : offsets) p.drawText(baseline + offset, title);
        p.setPen(QPen(color, 0));
        p.drawText(baseline, title);
    };
    labels = Array<QRectF>(positions().size());
    Array<QRectF> occupied;
    for (int i = 0; i < positions().size(); ++i)
        occupied.push_back(QRectF(xy(i) - QPointF(10, 10), QSizeF(20, 20)));
    for (int i = 0; i < positions().size(); ++i) {
        const auto at = xy(i);
        const bool winner = winners.contains(i);
        const bool pin = (winner || endNode == i) && i != source && i != markedNode;
        const bool selected = stops[i] || chosen.contains(i) || i == startNode || pin;
        const bool emphasis = disconnected.contains(i) || i == source || i == markedNode || i == focusNode || i == hover || i == preview;
        QColor color = winner ? QColor("#d76b08") : pin ? c.endMarker
                                                        : primary;
        if (i == source || i == markedNode) color = QColor("#a348d0");
        if (disconnected.contains(i)) color = c.endMarker;
        if (!selected && !emphasis) color = ink;
        auto disk = [&](QPointF center, qreal radius, QColor fill) {
            p.setBrush(fill);
            p.setPen(Qt::NoPen);
            p.drawEllipse(center, radius, radius);
        };
        if (emphasis || i == startNode) {
            QColor ring = color;
            ring.setAlpha(48);
            disk(at, 18, ring);
        }
        if (pin) {
            QPointF head = at - QPointF(0, 20);
            QPainterPath mark;
            mark.moveTo(at);
            mark.cubicTo(at + QPointF(-3, -6), head + QPointF(-14, 9), head + QPointF(-14, 0));
            mark.arcTo(QRectF(head - QPointF(14, 14), QSizeF(28, 28)), 180, -180);
            mark.cubicTo(head + QPointF(14, 9), at + QPointF(3, -6), at);
            stroke(mark, Qt::white, 3);
            p.fillPath(mark, color);
            if (winner) {
                QPainterPath flag(head + QPointF(-5, 7));
                flag.lineTo(head + QPointF(-5, -6));
                flag.lineTo(head + QPointF(7, -2));
                flag.lineTo(head + QPointF(-5, 2));
                stroke(flag, Qt::white, 2);
                p.fillPath(flag, Qt::white);
            } else
                disk(head, 5, Qt::white);
        } else {
            const int radius = i == startNode || emphasis ? 10 : chosen.contains(i) ? 8
                                                             : selected             ? 5
                                                                                    : 4;
            disk(at, radius + 1.6, Qt::white);
            disk(at, radius, color);
            if (i != startNode && !emphasis && !chosen.contains(i)) disk(at, radius - 2, Qt::white);
        }
        QFont font = QApplication::font();
        font.setWeight(QFont::Normal);
        font.setPixelSize(selected || emphasis ? 16 : 14);
        QFontMetricsF metrics(font);
        auto title = metrics.elidedText(db.name(i), Qt::ElideRight, 104);
        const double half = metrics.horizontalAdvance(title) / 2 + 3;
        const double h = showSupply ? 20 : 11;
        QRectF best;
        double lowest = 1e9;
        // Keep the name out of all incident roads, favoring above and below the point.
        for (auto delta : {QPointF(0, -h - (pin ? 39 : 11)), QPointF(0, h + 12), QPointF(half + 14, 0),
                           QPointF(-half - 14, 0), QPointF(half + 10, h + 5), QPointF(-half - 10, h + 5),
                           QPointF(half + 12, -h - 6), QPointF(-half - 12, -h - 6)}) {
            QRectF r(0, 0, half * 2, h * 2);
            r.moveCenter(at + delta);
            double cost = 0;
            for (const auto &other : occupied)
                if (other.intersects(r)) cost += 100;
            for (const auto &arc : db.graph.adj[i]) {
                const auto &line = lines[arc.edge];
                for (int j = 1; j < 20; ++j)
                    if (r.contains(line.pointAtPercent(j * .05))) cost += 1;
            }
            if (cost < lowest) {
                lowest = cost;
                best = r;
            }
            if (cost == 0) break;
        }
        occupied.push_back(best);
        labels[i] =
            world.inverted().mapRect(best.united(QRectF(at - QPointF(9, pin ? 34 : 9), at + QPointF(9, 9))));
        text(best.center() - QPointF(0, showSupply ? 9 : 0), title, font,
             selected || emphasis ? c.textPrimary : ink);
        if (showSupply) {
            font.setPixelSize(12);
            text(best.center() + QPointF(0, 10), QString::number(db.graph.regions[i].supply) + " 份", font, ink);
        }
    }
    QFont font = QApplication::font();
    font.setWeight(QFont::Normal);
    if (layer || scale > minimumScale * 1.42) {
        font.setPixelSize(12);
        for (int i = 0; i < lines.size() && !showSupply; ++i) {
            auto &r = db.graph.roads[i];
            QString number = QString::number(layer == 2 ? r.risk : r.length);
            auto center = lines[i].pointAtPercent(.5);
            QRectF box(0, 0, QFontMetricsF(font).horizontalAdvance(number) + 10, 18);
            box.moveCenter(center);
            bool overlaps = false;
            for (const auto &rect : occupied)
                if (rect.intersects(box)) {
                    overlaps = true;
                    break;
                }
            if (overlaps) continue;
            occupied.push_back(box);
            p.setBrush(halo);
            p.setPen(Qt::NoPen);
            p.drawRoundedRect(box, 5, 5);
            p.setPen(ink);
            p.setFont(font);
            p.drawText(box, Qt::AlignCenter, number);
        }
    }
    p.restore();
}
