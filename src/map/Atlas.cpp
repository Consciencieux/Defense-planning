#include "Atlas.h"
#include <QtWidgets>
#include <cmath>

namespace {
const QColor paper("#f4f5f7");
const QColor ink("#263140");
const QColor blue("#2758a1");
const QColor route("#1d4f86");
} // namespace

Atlas::Atlas(Store &store) : db(store) {
    setScene(new QGraphicsScene(this));
    setSceneRect(0, 0, 920, 610);
    setRenderHint(QPainter::Antialiasing);
    setRenderHint(QPainter::TextAntialiasing);
    setFrameShape(QFrame::NoFrame);
    setMouseTracking(true);
    setDragMode(ScrollHandDrag);
    setTransformationAnchor(AnchorUnderMouse);
    setBackgroundBrush(paper);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setMinimumSize(420, 340);
}

void Atlas::fit() { fitInView(sceneRect(), Qt::KeepAspectRatio); }

void Atlas::resizeEvent(QResizeEvent *event) {
    QGraphicsView::resizeEvent(event);
    fit();
}

void Atlas::zoom(double factor) {
    if (factor < 1 && transform().m11() * factor < qMin(width() / 920., height() / 610.))
        fit();
    else if (factor < 1 || transform().m11() < 4)
        scale(factor, factor);
}

void Atlas::setLayoutEditing(bool editing) {
    layoutEditing = editing;
    if (editing)
        draft = db.positions;
    else
        draft.clear();
    drag = pressedNode = -1;
    viewport()->setCursor(editing ? Qt::OpenHandCursor : Qt::ArrowCursor);
}

void Atlas::resetViewState() {
    active.clear();
    chosen.clear();
    startNode = endNode = focusNode = -1;
    viewport()->update();
}

void Atlas::wheelEvent(QWheelEvent *event) {
    zoom(std::pow(1.0015, event->angleDelta().y()));
    event->accept();
}

int Atlas::hit(QPointF point) const {
    for (int i = positions().size() - 1; i >= 0; --i)
        if (QRectF(positions()[i] - QPointF(43, 25), QSizeF(86, 50)).contains(point)) return i;
    return -1;
}

void Atlas::mousePressEvent(QMouseEvent *event) {
    press = event->pos();
    moved = false;
    int node = event->button() == Qt::LeftButton ? hit(mapToScene(press)) : -1;
    if (node >= 0) {
        if (layoutEditing)
            drag = node;
        else
            pressedNode = node;
        viewport()->setCursor(layoutEditing ? Qt::ClosedHandCursor : Qt::PointingHandCursor);
        return;
    }
    QGraphicsView::mousePressEvent(event);
}
void Atlas::contextMenuEvent(QContextMenuEvent *event) {
    if (layoutEditing) return;
    int node = hit(mapToScene(event->pos()));
    if (node < 0 || !editRegion) return;
    QMenu menu(this);
    auto *action = menu.addAction("编辑地域");
    if (menu.exec(event->globalPos()) == action) editRegion(node);
}

void Atlas::mouseMoveEvent(QMouseEvent *event) {
    QPointF point = mapToScene(event->pos());
    if (drag >= 0) {
        if ((press - event->pos()).manhattanLength() > 5) moved = true;
        if (moved) {
            auto position = QPointF(qBound(48., point.x(), 872.), qBound(30., point.y(), 580.));
            bool clear = std::none_of(positions().cbegin(), positions().cend(), [&](QPointF other) {
                return other != positions()[drag] && std::abs(other.x() - position.x()) < 83 &&
                       std::abs(other.y() - position.y()) < 46;
            });
            if (clear) draft[drag] = position;
            viewport()->update();
        }
        return;
    }
    int node = hit(point);
    QString tip;
    if (node >= 0) {
        tip = db.name(node) + QString("\n补给 %1 份").arg(db.graph.regions[node].supply);
    } else {
        for (auto road : db.graph.roads) {
            auto a = positions()[road.a], vector = positions()[road.b] - a;
            auto ratio = qBound(
                0., QPointF::dotProduct(point - a, vector) / qMax(1., QPointF::dotProduct(vector, vector)), 1.);
            if (QLineF(point, a + ratio * vector).length() < 10) {
                tip = QString("%1 至 %2\n里程 %3 里\n危险值 %4")
                          .arg(db.name(road.a), db.name(road.b))
                          .arg(road.length)
                          .arg(road.risk);
                break;
            }
        }
    }
    setToolTip(tip);
    QGraphicsView::mouseMoveEvent(event);
    if (!event->buttons()) viewport()->setCursor(node >= 0 ? Qt::PointingHandCursor : Qt::OpenHandCursor);
}

void Atlas::mouseReleaseEvent(QMouseEvent *event) {
    if (drag >= 0) {
        int node = std::exchange(drag, -1);
        if (moved && relocate) relocate(node);
        viewport()->setCursor(Qt::OpenHandCursor);
        return;
    }
    if (pressedNode >= 0) {
        int node = std::exchange(pressedNode, -1);
        if (select) select(node);
        viewport()->setCursor(Qt::PointingHandCursor);
        return;
    }
    QGraphicsView::mouseReleaseEvent(event);
}

void Atlas::drawBackground(QPainter *painter, const QRectF &area) {
    painter->fillRect(area, paper);
    painter->setPen(QPen(QColor(39, 49, 58, 10), 1));
    for (int x = 10; x < 920; x += 45)
        painter->drawLine(x, 0, x, 610);
    for (int y = 10; y < 610; y += 45)
        painter->drawLine(0, y, 920, y);

    for (QPointF center : {QPointF(25, 65), QPointF(885, 555), QPointF(400, 610), QPointF(905, 32)}) {
        for (int radius = 16; radius < 160; radius += 12) {
            QPainterPath ring;
            for (int i = 0; i <= 120; ++i) {
                double angle = i * 6.283185 / 120;
                double distance = radius * (1 + .09 * sin(5 * angle) + .05 * cos(8 * angle + radius * .016));
                QPointF point = center + QPointF(distance * cos(angle) * 1.32, distance * sin(angle) * .82);
                if (!i)
                    ring.moveTo(point);
                else
                    ring.lineTo(point);
            }
            painter->setPen(QPen(QColor(80, 99, 106, 24), 1));
            painter->setBrush(Qt::NoBrush);
            painter->drawPath(ring);
        }
    }

    QPainterPath river(QPointF(-500, 300));
    river.cubicTo(145, 160, 190, 484, 411, 363);
    river.cubicTo(553, 300, 718, 466, 865, 402);
    river.lineTo(1500, 290);
    painter->setPen(QPen(QColor("#d6e1f1"), 8));
    painter->drawPath(river);
    painter->setPen(QPen(QColor("#edf2f9"), 3));
    painter->drawPath(river);

    QFont font = painter->font();
    font.setPixelSize(14);
    font.setBold(true);
    painter->setFont(font);
    painter->setPen(QColor("#66717d"));
    painter->drawText(QRectF(43, 23, 30, 23), Qt::AlignCenter, "北");
    painter->setBrush(QColor("#66717d"));
    painter->drawPolygon(QPolygonF{{58, 49}, {65, 77}, {58, 70}, {51, 77}});

    QSet<int> routeNodes;
    for (int pass : {0, 1}) {
        for (int i = 0; i < int(db.graph.roads.size()); ++i) {
            bool selected = std::find(active.begin(), active.end(), i) != active.end();
            if (selected != pass) continue;
            auto road = db.graph.roads[i];
            if (selected) {
                routeNodes.insert(road.a);
                routeNodes.insert(road.b);
            }
            QLineF line(positions()[road.a], positions()[road.b]);
            painter->setPen(
                QPen(selected ? route : QColor("#a6afbd"), selected ? 5 : 2, Qt::SolidLine, Qt::RoundCap));
            painter->drawLine(line);
            const auto value = QString::number(showRisk ? road.risk : road.length);
            auto scale = transform().m11();
            font.setPixelSize(std::max(14, int(std::ceil(12 / scale))));
            font.setBold(selected);
            painter->setFont(font);
            QRectF tag(0, 0, painter->fontMetrics().horizontalAdvance(value) + 12, font.pixelSize() + 7);
            tag.moveCenter(line.center());
            painter->setPen(Qt::NoPen);
            painter->setBrush(selected ? route : QColor("#f9fafc"));
            painter->drawRoundedRect(tag, 6, 6);
            painter->setPen(selected ? Qt::white : QColor("#66717d"));
            painter->drawText(tag, Qt::AlignCenter, value);
        }
    }

    for (int i = 0; i < positions().size(); ++i) {
        auto center = positions()[i];
        QRectF box(center - QPointF(42, 22), QSizeF(84, 44));
        bool start = startNode == i, end = endNode == i;
        bool candidate = chosen.contains(i);
        bool focused = focusNode == i;
        QColor border = ink, fill = QColor("#ffffff"), text = ink;
        if (routeNodes.contains(i)) {
            border = route;
            text = route;
        }
        if (candidate) {
            border = blue;
            fill = QColor("#e3edfc");
            text = blue;
        }
        if (focused) {
            border = ink;
            fill = ink;
            text = Qt::white;
        }
        if (start || end) {
            border = blue;
            fill = blue;
            text = Qt::white;
        }
        painter->setPen(QPen(border, routeNodes.contains(i) || start || end || focused ? 2.5 : 1.4));
        painter->setBrush(fill);
        painter->drawRoundedRect(box, 7, 7);
        font.setPixelSize(std::max(18, int(std::ceil(14 / transform().m11()))));
        font.setBold(true);
        painter->setFont(font);
        painter->setPen(text);
        painter->drawText(box, Qt::AlignCenter, painter->fontMetrics().elidedText(db.name(i), Qt::ElideRight, 78));

        if (start || end) {
            auto drawBadge = [&](const QString &text, qreal xOffset) {
                QRectF badge(center + QPointF(xOffset, -36), QSizeF(24, 20));
                painter->setPen(Qt::NoPen);
                painter->setBrush(QColor("#183968"));
                painter->drawRoundedRect(badge, 5, 5);
                painter->setPen(Qt::white);
                font.setPixelSize(std::max(12, int(std::ceil(10 / transform().m11()))));
                painter->setFont(font);
                painter->drawText(badge, Qt::AlignCenter, text);
            };
            if (start && end) {
                drawBadge("起", 3);
                drawBadge("终", 27);
            } else {
                drawBadge(start ? "起" : "终", 27);
            }
        }
    }
}
