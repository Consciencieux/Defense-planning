#include "Atlas.h"
#include <QtWidgets>
#include <cmath>

Atlas::Atlas(Store &store) : db(store) {
    setScene(new QGraphicsScene(this));
    setSceneRect(0, 0, 920, 610);
    setRenderHint(QPainter::Antialiasing);
    setFrameShape(QFrame::NoFrame);
    setMouseTracking(true);
    setDragMode(ScrollHandDrag);
    setTransformationAnchor(AnchorUnderMouse);
    setBackgroundBrush(QColor("#f4f1e5"));
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
}
void Atlas::fit() { fitInView(sceneRect(), Qt::KeepAspectRatio); }
void Atlas::resizeEvent(QResizeEvent *e) {
    QGraphicsView::resizeEvent(e);
    fit();
}
void Atlas::zoom(double f) {
    if (f < 1 && transform().m11() * f < qMin(width() / 920., height() / 610.))
        fit();
    else if (f < 1 || transform().m11() < 4)
        scale(f, f);
}
void Atlas::wheelEvent(QWheelEvent *e) {
    zoom(std::pow(1.0015, e->angleDelta().y()));
    e->accept();
}
int Atlas::hit(QPointF p) const {
    for (int i = db.positions.size() - 1; i >= 0; --i)
        if (QRectF(db.positions[i] - QPointF(42, 24), QSizeF(84, 48)).contains(p)) return i;
    return -1;
}
void Atlas::mousePressEvent(QMouseEvent *e) {
    press = e->pos();
    moved = false;
    if (e->button() == Qt::LeftButton && (drag = hit(mapToScene(press))) >= 0) return;
    QGraphicsView::mousePressEvent(e);
}
void Atlas::contextMenuEvent(QContextMenuEvent *e) {
    int i = hit(mapToScene(e->pos()));
    if (i < 0) return;
    QMenu menu(this);
    auto action = menu.addAction("编辑地域 · " + db.name(i));
    if (menu.exec(e->globalPos()) == action) editRegion(i);
}
void Atlas::mouseMoveEvent(QMouseEvent *e) {
    auto p = mapToScene(e->pos());
    if (drag >= 0) {
        if ((press - e->pos()).manhattanLength() > 5) moved = true;
        if (moved) {
            auto pos = QPointF(qBound(48., p.x(), 872.), qBound(30., p.y(), 580.));
            if (std::none_of(db.positions.cbegin(), db.positions.cend(), [&](QPointF other) {
                    return other != db.positions[drag] && std::abs(other.x() - pos.x()) < 83 &&
                           std::abs(other.y() - pos.y()) < 46;
                }))
                db.positions[drag] = pos;
            viewport()->update();
        }
        return;
    }
    int i = hit(p);
    QString tip;
    if (i >= 0)
        tip = db.name(i) + "  ·  补给 " + QString::number(db.graph.regions[i].supply);
    else
        for (auto road : db.graph.roads) {
            auto a = db.positions[road.a], v = db.positions[road.b] - a;
            auto k = qBound(0., QPointF::dotProduct(p - a, v) / qMax(1., QPointF::dotProduct(v, v)), 1.);
            if (QLineF(p, a + k * v).length() < 10) {
                tip = QString("%1 — %2    %3 里    危险 %4")
                          .arg(db.name(road.a), db.name(road.b))
                          .arg(road.length)
                          .arg(road.risk);
                break;
            }
        }
    setToolTip(tip);
    QGraphicsView::mouseMoveEvent(e);
    if (i >= 0)
        viewport()->setCursor(Qt::PointingHandCursor);
    else if (!e->buttons())
        viewport()->setCursor(Qt::OpenHandCursor);
}
void Atlas::mouseReleaseEvent(QMouseEvent *e) {
    if (drag >= 0) {
        int i = std::exchange(drag, -1);
        if (moved)
            relocate(i);
        else
            select(i);
    } else
        QGraphicsView::mouseReleaseEvent(e);
}

void Atlas::drawBackground(QPainter *p, const QRectF &area) {
    QColor paper("#f4f1e5"), ink("#154f48"), red("#b9452d");
    p->fillRect(area, paper);
    p->setPen(QPen(QColor(57, 92, 79, 19), 1));
    for (int x = 10; x < 920; x += 45)
        p->drawLine(x, 0, x, 610);
    for (int y = 10; y < 610; y += 45)
        p->drawLine(0, y, 920, y);

    // 用等高线和水系绘制底图，路网随地域位置实时重绘。
    for (QPointF c : {QPointF(25, 65), QPointF(885, 555), QPointF(400, 610), QPointF(905, 32)}) {
        for (int r = 12; r < 164; r += 8) {
            QPainterPath ring;
            for (int i = 0; i <= 160; i++) {
                double a = i * 6.283185 / 160, d = r * (1 + .10 * sin(5 * a) + .07 * cos(8 * a + r * .016));
                QPointF q = c + QPointF(d * cos(a) * 1.32, d * sin(a) * .82);
                if (!i)
                    ring.moveTo(q);
                else
                    ring.lineTo(q);
            }
            p->setPen(QPen(QColor(61, 119, 96, 45), 1));
            p->setBrush(QColor(64, 128, 109, 4));
            p->drawPath(ring);
        }
    }
    QPainterPath river(QPointF(-500, 300));
    river.cubicTo(145, 160, 190, 484, 411, 363);
    river.cubicTo(553, 300, 718, 466, 865, 402);
    river.lineTo(1500, 290);
    p->setBrush(Qt::NoBrush);
    p->setPen(QPen(QColor("#b7d4cd"), 9));
    p->drawPath(river);
    p->setPen(QPen(QColor("#e7efe3"), 4));
    p->drawPath(river);
    auto font = p->font();
    font.setPixelSize(15);
    font.setBold(true);
    p->setFont(font);
    p->setPen(ink);
    p->drawText(QRectF(43, 23, 30, 23), Qt::AlignCenter, "北");
    p->setBrush(ink);
    p->drawPolygon(QPolygonF{{58, 49}, {66, 80}, {58, 72}, {50, 80}});
    QSet<int> lit;
    for (int pass : {0, 1})
        for (int i = 0; i < int(db.graph.roads.size()); ++i) {
            bool on = std::find(active.begin(), active.end(), i) != active.end();
            if (on != pass) continue;
            auto e = db.graph.roads[i];
            if (on) {
                lit.insert(e.a);
                lit.insert(e.b);
            }
            QLineF line(db.positions[e.a], db.positions[e.b]);
            p->setPen(QPen(on ? red : QColor("#8c9e8e"), on ? 5 : 2, Qt::SolidLine, Qt::RoundCap));
            p->drawLine(line);
            QRectF tag(line.center() - QPointF(18, 11), QSizeF(36, 22));
            p->setPen(Qt::NoPen);
            p->setBrush(on ? red : paper);
            p->drawRoundedRect(tag, 8, 8);
            p->setPen(on ? Qt::white : QColor("#4f675f"));
            p->drawText(tag, Qt::AlignCenter, QString::number(showRisk ? e.risk : e.length));
        }
    font.setPixelSize(18);
    p->setFont(font);
    for (int i = 0; i < db.positions.size(); ++i) {
        auto c = db.positions[i];
        QRectF box(c - QPointF(40, 21), QSizeF(80, 42));
        bool marked = focusNode == i || chosen.contains(i);
        auto color = marked ? red : ink;
        p->setPen(Qt::NoPen);
        p->setBrush(QColor(40, 60, 45, 35));
        p->drawRoundedRect(box.translated(0, 4), 9, 9);
        p->setPen(QPen(lit.contains(i) ? red : color, lit.contains(i) ? 3 : 1.5));
        p->setBrush(marked ? red : lit.contains(i) ? ink : QColor("#fffcf2"));
        p->drawRoundedRect(box, 9, 9);
        p->setPen(marked || lit.contains(i) ? Qt::white : ink);
        p->drawText(box, Qt::AlignCenter, p->fontMetrics().elidedText(db.name(i), Qt::ElideRight, 76));
    }
}
