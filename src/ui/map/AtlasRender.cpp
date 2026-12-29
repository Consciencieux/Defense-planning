#include "Atlas.h"
#include "ui/Theme.h"
#include <QtWidgets>

// 绘制所需数据每帧重建，Atlas 保管持续的交互状态和命中区域。
struct Atlas::RenderFrame {
    Atlas &atlas;
    QPainter &p;
    const QTransform world, inverseWorld;
    const bool dark, showSupply;
    const ThemePalette &c;
    const QColor ink, halo, primary, edge, road;
    QList<QPainterPath> lines;
    QList<QList<int>> incident;
    QList<bool> stops;
    QList<QRectF> occupied;

    RenderFrame(Atlas &view, QPainter &painter)
        : atlas(view), p(painter), world(p.worldTransform()), inverseWorld(world.inverted()),
          dark(UiTheme::instance().dark()), showSupply(view.layer == 3),
          c(UiTheme::instance().palette()),
          ink(dark ? "#dce4ee" : "#475260"), halo(dark ? "#202731" : "#fffefa"),
          primary(c.startMarker), edge(dark ? "#414956" : "#d3cfc0"),
          road(dark ? "#555f6e" : "#fffefd"), stops(view.db.graph().vertexCount()) {}

    QPointF xy(int i) const { return world.map(atlas.db.position(i)); }
    void stroke(const QPainterPath &path, QColor color, qreal width) {
        p.strokePath(path, QPen(color, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    }
    void text(QPointF center, const QString &title, const QFont &font, const QColor &color) {
        const QFontMetricsF metrics(font);
        const QPointF baseline(center.x() - metrics.horizontalAdvance(title) / 2,
                               center.y() + (metrics.ascent() - metrics.descent()) / 2);
        const QPointF offsets[] = {{1.5, 0}, {-1.5, 0}, {0, 1.5}, {0, -1.5}, {1.1, 1.1}, {-1.1, 1.1}, {1.1, -1.1}, {-1.1, -1.1}};
        p.setFont(font);
        p.setPen(QPen(halo, 0));
        for (const auto &offset : offsets) p.drawText(baseline + offset, title);
        p.setPen(QPen(color, 0));
        p.drawText(baseline, title);
    }
    void disk(QPointF center, qreal radius, QColor fill) {
        p.setBrush(fill);
        p.setPen(Qt::NoPen);
        p.drawEllipse(center, radius, radius);
    }

    void drawRoads() {
        // 同一帧的标注和曲线使用相同的道路下标。
        incident.resize(atlas.db.graph().vertexCount());
        for (int i = 0; i < atlas.displayRoads.size(); ++i) {
            const Road &r = atlas.displayRoads[i];
            incident[r.a].append(i);
            incident[r.b].append(i);
            lines.push_back(world.map(atlas.roadPath(i)));
            stroke(lines.back(), edge, 5);
        }
        for (const auto &line : lines)
            stroke(line, road, 3.3);
        // 定位与菜单反馈先于结果线绘制；重合时加宽外沿，保留结果线本身。
        constexpr qreal routeBorderWidth = 8;
        for (int index : {atlas.locatedRoad, atlas.markedRoad}) {
            if (index < 0 || index >= int(lines.size())) continue;
            const bool onRoute = atlas.active.contains(index);
            stroke(lines[index], halo, onRoute ? routeBorderWidth + 4 : 8);
            stroke(lines[index], c.accent, onRoute ? routeBorderWidth + 2 : 4.5);
        }
        for (int index : atlas.active) {
            const auto &r = atlas.displayRoads[index];
            stops[r.a] = stops[r.b] = true;
            stroke(lines[index], dark ? "#164b91" : "#0057da", routeBorderWidth);
        }
        for (int index : atlas.active)
            stroke(lines[index], primary, 5.5);
        if ((atlas.placing || atlas.source >= 0) && atlas.viewport()->underMouse()) {
            QPoint cursor = atlas.viewport()->mapFromGlobal(QCursor::pos());
            p.setPen(QPen(primary, 2, Qt::DashLine));
            if (atlas.source >= 0) p.drawLine(xy(atlas.source), QPointF(cursor));
            p.drawEllipse(cursor, 9, 9);
        }
    }

    QRectF regionLabelBounds(int i, QPointF at, double half, double h, bool pin) const {
        QRectF best;
        double lowest = 1e9;
        // 优先选择顶点上下方的标注位置，并减少与邻接曲线和已有标注的重叠。
        for (auto delta : {QPointF(0, -h - (pin ? 39 : 11)), QPointF(0, h + 12), QPointF(half + 14, 0),
                           QPointF(-half - 14, 0), QPointF(half + 10, h + 5), QPointF(-half - 10, h + 5),
                           QPointF(half + 12, -h - 6), QPointF(-half - 12, -h - 6)}) {
            QRectF r(0, 0, half * 2, h * 2);
            r.moveCenter(at + delta);
            double cost = 0;
            for (const auto &other : occupied)
                if (other.intersects(r)) cost += 100;
            for (int index : incident[i]) {
                const auto &line = lines[index];
                for (int j = 1; j < 20; ++j)
                    if (r.contains(line.pointAtPercent(j * .05))) cost += 1;
            }
            if (cost < lowest) {
                lowest = cost;
                best = r;
            }
            if (cost == 0) break;
        }
        return best;
    }

    void drawRegions() {
        // 标记和文字在屏幕坐标系中绘制，不随地图倍率改变字号。
        p.setRenderHint(QPainter::TextAntialiasing, true);
        atlas.labels = QList<QRectF>(atlas.db.graph().vertexCount());
        for (int i = 0; i < atlas.db.graph().vertexCount(); ++i)
            occupied.push_back(QRectF(xy(i) - QPointF(10, 10), QSizeF(20, 20)));
        for (int i = 0; i < atlas.db.graph().vertexCount(); ++i) {
            const auto at = xy(i);
            const bool winner = atlas.winners.contains(i);
            const bool pin = (winner || atlas.endNode == i) && i != atlas.source && i != atlas.markedNode;
            const bool selected = stops[i] || atlas.chosen.contains(i) || i == atlas.startNode || pin;
            const bool emphasis = atlas.disconnected.contains(i) || i == atlas.source || i == atlas.markedNode ||
                                  i == atlas.focusNode || i == atlas.hover || i == atlas.preview;
            QColor color = winner ? QColor("#d76b08") : pin ? c.endMarker
                                                            : primary;
            if (i == atlas.source || i == atlas.markedNode) color = QColor("#a348d0");
            if (atlas.disconnected.contains(i)) color = c.endMarker;
            if (!selected && !emphasis) color = ink;
            if (emphasis || i == atlas.startNode) {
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
                const int radius = i == atlas.startNode || emphasis ? 10
                                   : atlas.chosen.contains(i)       ? 8
                                   : selected                       ? 5
                                                                    : 4;
                disk(at, radius + 1.6, Qt::white);
                disk(at, radius, color);
                if (i != atlas.startNode && !emphasis && !atlas.chosen.contains(i)) disk(at, radius - 2, Qt::white);
            }
            QFont font = QApplication::font();
            font.setWeight(QFont::Normal);
            font.setPixelSize(selected || emphasis ? 16 : 14);
            QFontMetricsF metrics(font);
            auto title = metrics.elidedText(atlas.db.name(i), Qt::ElideRight, 104);
            const double half = metrics.horizontalAdvance(title) / 2 + 3;
            const double h = showSupply ? 20 : 11;
            const auto best = regionLabelBounds(i, at, half, h, pin);
            occupied.push_back(best);
            atlas.labels[i] =
                inverseWorld.mapRect(best.united(QRectF(at - QPointF(9, pin ? 34 : 9), at + QPointF(9, 9))));
            text(best.center() - QPointF(0, showSupply ? 9 : 0), title, font,
                 selected || emphasis ? c.textPrimary : ink);
            if (showSupply) {
                font.setPixelSize(12);
                text(best.center() + QPointF(0, 10), QString::number(atlas.db.graph().region(i).supply) + " 份", font, ink);
            }
        }
    }

    // 道路标注复用地域标注的占位信息，遇到重叠则不绘制该标注。
    void drawRoadLabels() {
        const auto scale = atlas.transform().m11();
        QFont font = QApplication::font();
        font.setWeight(QFont::Normal);
        if (atlas.layer || scale > atlas.minimumScale * 1.42) {
            font.setPixelSize(12);
            for (int i = 0; i < lines.size() && !showSupply; ++i) {
                auto r = atlas.displayRoads[i];
                QString number = QString::number(atlas.layer == 2 ? r.risk : r.length);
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
    }
};

// 底图使用地图坐标，标注与线宽使用屏幕坐标；每帧保持绘制顺序。
void Atlas::drawBackground(QPainter *painter, const QRectF &area) {
    auto &p = *painter;
    const bool dark = UiTheme::instance().dark();
    static const QImage lightMap(":/resources/terrain/light.png"), darkMap(":/resources/terrain/dark.png");
    p.save();
    p.fillRect(area, dark ? QColor("#272c36") : QColor("#f5f3eb"));
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.drawImage(terrainBounds.topLeft(), dark ? darkMap : lightMap);
    p.restore();
    p.save();
    RenderFrame frame(*this, p);
    p.resetTransform();
    frame.drawRoads();
    frame.drawRegions();
    frame.drawRoadLabels();
    p.restore();
}
