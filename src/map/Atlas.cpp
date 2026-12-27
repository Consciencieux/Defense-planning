#include "Terrain.h"
#include "Atlas.h"
#include "ui/Theme.h"
#include <QtWidgets>
#include <algorithm>
#include <cmath>

namespace {
constexpr qreal maximumScale = 4.0;
}

Atlas::Atlas(Store &store, QWidget *parent) : QGraphicsView(parent), db(store) {
    setScene(new QGraphicsScene(this));
    setSceneRect(-570, -320, 1900, 1280);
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
        if (viewChanged) viewChanged();
    }
    travel.setStartValue(start);
    travel.setEndValue(positions()[node]);
    travel.start();
}

void Atlas::fit() {
    travel.stop();
    const QRect usable = viewport()->rect().marginsRemoved(overlayMargins);
    minimumScale = std::clamp(std::min(usable.width() / 920., usable.height() / 610.), .2, maximumScale);
    setTransform(QTransform::fromScale(minimumScale, minimumScale));
    centerOn(QPointF(460, 305) - QPointF(usable.center() - viewport()->rect().center()) / minimumScale);
    setDragMode(NoDrag);
    if (viewChanged) viewChanged();
}

void Atlas::setOverlayMargins(const QMargins &margins) {
    if (overlayMargins == margins) return;
    overlayMargins = margins;
    fit();
}

void Atlas::resizeEvent(QResizeEvent *event) {
    QGraphicsView::resizeEvent(event);
    fit();
}

void Atlas::zoom(double factor) {
    travel.stop();
    if (minimumScale <= 0) fit();
    const qreal current = transform().m11();
    if (factor < 1) {
        if (current * factor <= minimumScale + 1e-6)
            fit();
        else
            scale(factor, factor);
    } else if (factor > 1 && current < maximumScale - 1e-6) {
        const qreal next = qMin(maximumScale, current * factor);
        scale(next / current, next / current);
    }
    setDragMode(atMinimumZoom() ? NoDrag : ScrollHandDrag);
    if (viewChanged) viewChanged();
}

bool Atlas::atMinimumZoom() const { return minimumScale > 0 && transform().m11() <= minimumScale + 1e-6; }

bool Atlas::atMaximumZoom() const { return minimumScale > 0 && transform().m11() >= maximumScale - 1e-6; }

void Atlas::setLayoutEditing(bool editing) {
    layoutEditing = editing;
    if (editing)
        draft = db.positions;
    else
        draft.clear();
    drag = -1;
    viewport()->setCursor(editing ? Qt::OpenHandCursor : Qt::ArrowCursor);
}

void Atlas::wheelEvent(QWheelEvent *event) {
    zoom(std::pow(1.0015, event->angleDelta().y()));
    event->accept();
}

int Atlas::hit(QPointF point) const {
    for (int i = positions().size() - 1; i >= 0; --i)
        if (QLineF(point, positions()[i]).length() * transform().m11() < 15 || labels.value(i).contains(point))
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
bool Atlas::onAlternate(QPointF point) const {
    if (alternate.empty() || !switchRoute || source >= 0) return false;
    if (alternateTag.contains(point)) return true;
    const int edge = roadAt(point);
    return edge >= 0 && std::find(active.begin(), active.end(), edge) == active.end() &&
           std::find(alternate.begin(), alternate.end(), edge) != alternate.end();
}

void Atlas::mousePressEvent(QMouseEvent *event) {
    travel.stop();
    press = event->pos();
    moved = false;
    int node = event->button() == Qt::LeftButton ? hit(mapToScene(press)) : -1;
    if (node >= 0) {
        setLayoutEditing(true);
        drag = node;
        viewport()->setCursor(Qt::ClosedHandCursor);
        return;
    }
    if (event->button() == Qt::LeftButton && onAlternate(mapToScene(press))) {
        switchRoute();
        return;
    }
    QGraphicsView::mousePressEvent(event);
}

int Atlas::roadAt(QPointF point) const {
    int best = -1;
    double distance = 9 / transform().m11();
    for (int i = 0; i < int(db.graph.roads.size()); ++i) {
        auto points = roadPath(i).toSubpathPolygons().value(0);
        for (int j = 1; j < points.size(); ++j) {
            const auto a = points[j - 1], v = points[j] - a;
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
    if (layoutEditing || !context) return;
    auto point = mapToScene(event->pos());
    int node = hit(point);
    markedNode = node;
    markedRoad = node < 0 ? roadAt(point) : -1;
    viewport()->update();
    context(node, markedRoad, point, event->globalPos());
    markedRoad = -1;
    markedNode = -1;
    viewport()->update();
}

void Atlas::mouseMoveEvent(QMouseEvent *event) {
    QPointF point = mapToScene(event->pos());
    if (drag >= 0) {
        if ((press - event->pos()).manhattanLength() > 5) moved = true;
        if (moved) {
            auto target = db.positions[drag] + point - mapToScene(press);
            auto position = QPointF(qBound(46., target.x(), 874.), qBound(28., target.y(), 582.));
            bool clear = std::none_of(positions().cbegin(), positions().cend(), [&](QPointF other) {
                return other != positions()[drag] && std::abs(other.x() - position.x()) < 85 &&
                       std::abs(other.y() - position.y()) < 50;
            });
            if (clear) draft[drag] = position;
            viewport()->update();
        }
        return;
    }
    int node = hit(point);
    QString tip;
    if (node >= 0) {
        tip = db.name(node) + QString("\n补给 %1 份\n相连道路 %2 条")
                                  .arg(db.graph.regions[node].supply)
                                  .arg(db.graph.adj[node].size());
    } else if (int index = roadAt(point); index >= 0) {
        auto road = db.graph.roads[index];
        tip = QString("%1 至 %2\n里程 %3 里\n危险值 %4")
                  .arg(db.name(road.a), db.name(road.b))
                  .arg(road.length)
                  .arg(road.risk);
    }
    setToolTip(tip);
    QGraphicsView::mouseMoveEvent(event);
    if (!event->buttons())
        viewport()->setCursor(node >= 0 || onAlternate(point) ? Qt::PointingHandCursor
                              : atMinimumZoom()               ? Qt::ArrowCursor
                                                              : Qt::OpenHandCursor);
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
    if (drag >= 0) {
        int node = std::exchange(drag, -1);
        if (moved && relocate && draft[node] != db.positions[node]) relocate(node);
        setLayoutEditing(false);
        viewport()->update();
        if (!moved && select) select(node);
        return;
    }
    QGraphicsView::mouseReleaseEvent(event);
}

void Atlas::drawBackground(QPainter *painter, const QRectF &area) {
    auto &p = *painter;
    const bool dark = UiTheme::instance().dark();
    const bool showSupply = layer == 3;
    const auto &c = UiTheme::instance().palette();
    drawTerrain(p, area, dark);
    const QColor ink(dark ? "#dce4ee" : "#475260"), halo(dark ? "#202731" : "#fffefa");
    const QColor primary(dark ? "#54aeff" : "#0575ff"), alt(dark ? "#6877bd" : "#969bea");
    const QColor edge(dark ? "#414956" : "#d3cfc0"), road(dark ? "#555f6e" : "#fffefd");
    const auto scale = transform().m11();
    p.save();
    const auto world = p.worldTransform();
    p.resetTransform();
    auto xy = [&](int i) { return world.map(positions()[i]); };
    auto stroke = [&](const QPainterPath &path, QColor color, qreal width) {
        p.strokePath(path, QPen(color, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    };
    QList<QPainterPath> lines;
    QSet<int> stops;
    for (int i = 0; i < int(db.graph.roads.size()); ++i) {
        lines << world.map(roadPath(i));
        stroke(lines.last(), edge, 5);
    }
    for (const auto &line : lines)
        stroke(line, road, 3.3);
    for (int index : alternate)
        stroke(lines[index], alt, 6);
    for (int index : active) {
        const auto &r = db.graph.roads[index];
        stops << r.a << r.b;
        stroke(lines[index], dark ? "#164b91" : "#0057da", 8);
    }
    for (int index : active)
        stroke(lines[index], primary, 5.5);
    if (markedRoad >= 0) stroke(lines[markedRoad], c.endMarker, 7);

    // Place type in screen space so zooming reveals detail without magnifying labels.
    auto text = [&](QPointF center, QString title, QFont font, QColor color) {
        QPainterPath shape;
        shape.addText(QPointF(), font, title);
        shape.translate(center - shape.boundingRect().center());
        stroke(shape, halo, 3.5);
        p.fillPath(shape, color);
    };
    labels.clear();
    labels.resize(positions().size());
    QList<QRectF> occupied;
    for (int i = 0; i < positions().size(); ++i)
        occupied << QRectF(xy(i) - QPointF(10, 10), QSizeF(20, 20));
    for (int i = 0; i < positions().size(); ++i) {
        const auto at = xy(i);
        const bool winner = i == focusNode && chosen.contains(i);
        const bool pin = (winner || endNode == i) && i != source && i != markedNode;
        const bool selected = stops.contains(i) || chosen.contains(i) || i == startNode || pin;
        const bool emphasis = i == source || i == markedNode || i == focusNode || i == hover || i == preview;
        QColor color = winner ? QColor("#d76b08") : pin ? c.endMarker : primary;
        if (i == source || i == markedNode) color = QColor("#a348d0");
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
            const int radius = i == startNode || emphasis ? 10 : chosen.contains(i) ? 8 : selected ? 5 : 4;
            disk(at, radius + 1.6, Qt::white);
            disk(at, radius, color);
            if (i != startNode && !emphasis && !chosen.contains(i)) disk(at, radius - 2, Qt::white);
        }
        QFont font = p.font();
        font.setPixelSize(selected || emphasis ? 16 : 14);
        font.setWeight(selected || emphasis ? QFont::DemiBold : QFont::Medium);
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
        occupied << best;
        labels[i] =
            world.inverted().mapRect(best.united(QRectF(at - QPointF(9, pin ? 34 : 9), at + QPointF(9, 9))));
        text(best.center() - QPointF(0, showSupply ? 9 : 0), title, font,
             selected || emphasis ? c.textPrimary : ink);
        if (showSupply) {
            font.setPixelSize(12);
            text(best.center() + QPointF(0, 10), QString::number(db.graph.regions[i].supply) + " 份", font, ink);
        }
    }
    QFont font = p.font();
    font.setWeight(QFont::DemiBold);
    if (layer || scale > minimumScale * 1.42) {
        font.setPixelSize(12);
        for (int i = 0; i < lines.size() && !showSupply; ++i) {
            auto &r = db.graph.roads[i];
            QString number = QString::number(layer == 2 ? r.risk : r.length);
            auto center = lines[i].pointAtPercent(.5);
            QRectF box(0, 0, QFontMetricsF(font).horizontalAdvance(number) + 10, 18);
            box.moveCenter(center);
            if (std::any_of(occupied.begin(), occupied.end(), [&](auto rect) { return rect.intersects(box); }))
                continue;
            occupied << box;
            p.setBrush(halo);
            p.setPen(Qt::NoPen);
            p.drawRoundedRect(box, 5, 5);
            p.setPen(ink);
            p.setFont(font);
            p.drawText(box, Qt::AlignCenter, number);
        }
    }
    alternateTag = {};
    auto tagRoute = [&](const std::vector<int> &edges, const QString &name, bool secondary) {
        if (layer || name.isEmpty() || edges.empty() || scale >= minimumScale * 1.42) return;
        font.setPixelSize(14);
        p.setFont(font);
        QRectF tag(0, 0, QFontMetricsF(font).horizontalAdvance(name) + 24, 31);
        auto point = lines[edges[edges.size() / 2]].pointAtPercent(.5);
        for (int dir : {-1, 1}) {
            tag.moveCenter(point + QPointF(0, dir * 30));
            if (std::any_of(occupied.begin(), occupied.end(), [&](auto r) { return r.intersects(tag); })) continue;
            QPainterPath badge;
            badge.addRoundedRect(tag, 9, 9);
            badge.moveTo(point + QPointF(-7, dir * 16));
            badge.lineTo(point + QPointF(0, dir * 7));
            badge.lineTo(point + QPointF(7, dir * 16));
            if (secondary) {
                stroke(badge, alt, 2);
                alternateTag = world.inverted().mapRect(tag);
            }
            p.fillPath(badge, secondary ? c.bgPanel : dark ? QColor("#155ca8") : QColor("#095dd1"));
            p.setPen(secondary ? c.textPrimary : Qt::white);
            p.drawText(tag, Qt::AlignCenter, name);
            occupied << tag;
            break;
        }
    };
    tagRoute(active, caption, false);
    tagRoute(alternate, alternateCaption, true);
    p.restore();
}
