#pragma once
#include <QtWidgets>
#include <cmath>

namespace Ui {
enum class LineIcon {
    Chevron,
    Sun,
    Moon,
    Map,
    Route,
    Network,
    Camp,
    Swap,
    People,
    History,
    Layers,
    Logout,
    Play,
    Check,
    Plus,
    Minus,
    Fit,
    Search,
    Close
};

inline void drawLineIcon(QPainter *painter, const QRectF &rect, LineIcon icon, const QColor &color) {
    const qreal view = icon == LineIcon::Check ? 16 : 24;
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->translate(rect.topLeft());
    painter->scale(rect.width() / view, rect.height() / view);
    painter->setBrush(Qt::NoBrush);
    painter->setPen(QPen(color, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    switch (icon) {
    case LineIcon::Map:
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor("#246bf5"));
        painter->drawRoundedRect(QRectF(0, 0, 24, 24), 6, 6);
        painter->setBrush(Qt::white);
        painter->drawPolygon(QPolygonF{{4, 6.5}, {9, 4.5}, {9, 17.5}, {4, 19.5}});
        painter->drawPolygon(QPolygonF{{15, 6.5}, {20, 4.5}, {20, 17.5}, {15, 19.5}});
        painter->setBrush(QColor("#a4d5ff"));
        painter->drawPolygon(QPolygonF{{10, 4.5}, {14, 6.5}, {14, 19.5}, {10, 17.5}});
        break;
    case LineIcon::Route: {
        painter->drawEllipse(QPointF(5, 6), 2.5, 2.5);
        painter->drawEllipse(QPointF(19, 18), 2.5, 2.5);
        QPainterPath path(QPointF(8, 6));
        path.lineTo(17, 6);
        path.cubicTo(22, 6, 22, 12, 17, 12);
        path.lineTo(7, 12);
        path.cubicTo(2, 12, 2, 18, 7, 18);
        path.lineTo(16, 18);
        painter->drawPath(path);
        break;
    }
    case LineIcon::Network:
        painter->drawLine(6, 16, 11, 8);
        painter->drawLine(13, 8, 18, 16);
        painter->drawLine(8, 18, 16, 18);
        for (QPointF p : {QPointF(5, 18), QPointF(19, 18), QPointF(12, 5)})
            painter->drawEllipse(p, 2.8, 2.8);
        break;
    case LineIcon::Camp:
        painter->drawPolyline(QPolygonF{{10, 3}, {21, 20}, {3, 20}, {14, 3}});
        painter->drawPolyline(QPolygonF{{8, 20}, {12, 13}, {16, 20}});
        break;
    case LineIcon::Swap:
        painter->drawPolyline(QPolygonF{{3, 8}, {7, 4}, {7, 20}});
        painter->drawPolyline(QPolygonF{{21, 16}, {17, 20}, {17, 4}});
        break;
    case LineIcon::People:
        painter->drawEllipse(QPointF(9, 8), 3.5, 3.5);
        painter->drawArc(QRectF(2, 14, 14, 12), 0, 2880);
        painter->drawArc(QRectF(12, 4, 7, 7), -1180, 2400);
        painter->drawArc(QRectF(11, 14, 11, 12), 0, 1180);
        break;
    case LineIcon::History:
        painter->drawEllipse(QPointF(12, 12), 9, 9);
        painter->drawPolyline(QPolygonF{{12, 6}, {12, 12}, {16, 14}});
        break;
    case LineIcon::Layers:
        painter->drawPolygon(QPolygonF{{2, 8}, {12, 3}, {22, 8}, {12, 13}});
        for (int y : {12, 16})
            painter->drawPolyline(QPolygonF{{2., double(y)}, {12., double(y + 5)}, {22., double(y)}});
        break;
    case LineIcon::Logout:
        painter->drawPolyline(QPolygonF{{10, 4}, {4, 4}, {4, 20}, {10, 20}});
        painter->drawLine(9, 12, 21, 12);
        painter->drawPolyline(QPolygonF{{16, 7}, {21, 12}, {16, 17}});
        break;
    case LineIcon::Play:
        painter->drawPolygon(QPolygonF{{6, 4}, {20, 12}, {6, 20}});
        break;
    case LineIcon::Chevron: {
        QPainterPath path(QPointF(7, 10));
        path.lineTo(12, 15);
        path.lineTo(17, 10);
        painter->drawPath(path);
        break;
    }
    case LineIcon::Sun:
        painter->drawEllipse(QPointF(12, 12), 3.5, 3.5);
        for (int i = 0; i < 8; ++i) {
            const qreal angle = i * 3.14159265358979323846 / 4;
            painter->drawLine(QPointF(12 + 7.5 * cos(angle), 12 + 7.5 * sin(angle)),
                              QPointF(12 + 9.5 * cos(angle), 12 + 9.5 * sin(angle)));
        }
        break;
    case LineIcon::Moon: {
        QPainterPath path(QPointF(19.5, 15.5));
        path.cubicTo(17.2, 16.4, 14.2, 15.5, 12.2, 13.4);
        path.cubicTo(10.2, 11.3, 9.6, 8.4, 10.5, 5.5);
        path.cubicTo(6.3, 6.4, 3.6, 10.2, 4.4, 14.3);
        path.cubicTo(5.2, 18.4, 9.1, 21.1, 13.3, 20.4);
        path.cubicTo(15.7, 20, 18, 18.2, 19.5, 15.5);
        painter->drawPath(path);
        break;
    }
    case LineIcon::Check: {
        QPainterPath path(QPointF(4, 8.2));
        path.lineTo(6.4, 10.6);
        path.lineTo(12, 5.8);
        painter->drawPath(path);
        break;
    }
    case LineIcon::Plus:
        painter->drawLine(QPointF(12, 6), QPointF(12, 18));
        painter->drawLine(QPointF(6, 12), QPointF(18, 12));
        break;
    case LineIcon::Minus:
        painter->drawLine(QPointF(6, 12), QPointF(18, 12));
        break;
    case LineIcon::Fit: {
        QPainterPath path(QPointF(4, 9));
        path.lineTo(4, 4);
        path.lineTo(9, 4);
        path.moveTo(15, 4);
        path.lineTo(20, 4);
        path.lineTo(20, 9);
        path.moveTo(20, 15);
        path.lineTo(20, 20);
        path.lineTo(15, 20);
        path.moveTo(9, 20);
        path.lineTo(4, 20);
        path.lineTo(4, 15);
        painter->drawPath(path);
        break;
    }
    case LineIcon::Search:
        painter->drawEllipse(QPointF(10.5, 10.5), 6.5, 6.5);
        painter->drawLine(QPointF(15.5, 15.5), QPointF(20, 20));
        break;
    case LineIcon::Close:
        painter->drawLine(QPointF(7, 7), QPointF(17, 17));
        painter->drawLine(QPointF(17, 7), QPointF(7, 17));
        break;
    }
    painter->restore();
}

class LineIconEngine : public QIconEngine {
    LineIcon icon;
    QColor color;

  public:
    LineIconEngine(LineIcon name, QColor tint) : icon(name), color(std::move(tint)) {}
    QIconEngine *clone() const override { return new LineIconEngine(icon, color); }
    void paint(QPainter *painter, const QRect &rect, QIcon::Mode, QIcon::State) override {
        drawLineIcon(painter, QRectF(rect), icon, color);
    }
    QPixmap pixmap(const QSize &size, QIcon::Mode mode, QIcon::State state) override {
        QPixmap image(size);
        image.fill(Qt::transparent);
        QPainter painter(&image);
        paint(&painter, QRect(QPoint(0, 0), size), mode, state);
        return image;
    }
};

inline QIcon lineIcon(LineIcon icon, const QColor &color) { return QIcon(new LineIconEngine(icon, color)); }
} // namespace Ui
