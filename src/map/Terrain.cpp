#include "Terrain.h"
#include <cmath>
#include <algorithm>
#include "core/Array.h"
#include <future>

namespace {
// Layout coordinates are schematic. The relief never changes graph distances.
float noise(float x, float y) {
    static const auto field = [] {
        Array<float> grid(256 * 256);
        quint32 state = 3515;
        for (auto &value : grid) {
            state = 1664525u * state + 1013904223u;
            value = float(state >> 8) / 8388608.f - 1.f;
        }
        return grid;
    }();
    int i = int(std::floor(x)), j = int(std::floor(y));
    auto at = [](int u, int v) { return field[(v & 255) * 256 + (u & 255)]; };
    auto smooth = [](float t) { return t * t * (3 - 2 * t); };
    float u = smooth(x - i), v = smooth(y - j);
    return std::lerp(std::lerp(at(i, j), at(i + 1, j), u), std::lerp(at(i, j + 1), at(i + 1, j + 1), u), v);
}

float heightAt(float x, float y) {
    float u = x + 13 * noise(x / 53, y / 67), v = y + 18 * noise(x / 80, y / 52);
    auto ridge = [&](float cx, float cy, float width, float height, float slope) {
        float dx = (u - cx) / width, dy = (v - cy - (u - cx) * slope) / height;
        return std::max(0.f, 1.f - dx * dx - dy * dy);
    };
    float mountain =
        std::max({ridge(125, 55, 460, 122, -.45), ridge(510, -10, 490, 91, .15), ridge(310, 365, 355, 76, -.18),
                  ridge(96, 602, 540, 142, .14), ridge(619, 175, 153, 71, -.6), ridge(704, 656, 380, 119, -.32),
                  ridge(-105, 371, 175, 370, -.4)});
    float value = mountain * .89f;
    u = x + 6 * noise(x / 31, y / 40);
    v = y + 7 * noise(x / 37, y / 28);
    for (float weight : {.46f, .23f, .12f, .08f, .045f, .022f}) {
        value += weight * (.48f - std::abs(noise(u / 44, v / 27)));
        float next = 1.63f * u - 1.24f * v;
        v = 1.24f * u + 1.63f * v;
        u = next;
    }
    return value;
}

struct ReliefPalette {
    QColor land, hills, water;
    float shadeScale;
};

struct ReliefTiles { QImage images[2]; };

const ReliefPalette reliefPalettes[]{
    {QColor("#f6f4ee"), QColor("#baddb6"), QColor("#a3dbf6"), 1.f},
    {QColor("#272c36"), QColor("#254039"), QColor("#214b6b"), .46f}
};

ReliefTiles relief() {
    ReliefTiles tiles{QImage(terrainBounds.size(), QImage::Format_RGB32),
                      QImage(terrainBounds.size(), QImage::Format_RGB32)};
    float previous[terrainBounds.width()]{};
    for (int j = 0; j < terrainBounds.height(); ++j) {
        QRgb *lines[2]{
            reinterpret_cast<QRgb *>(tiles.images[0].scanLine(j)),
            reinterpret_cast<QRgb *>(tiles.images[1].scanLine(j))};
        float y = j + terrainBounds.y(), west = 0;
        for (int i = 0; i < terrainBounds.width(); ++i) {
            float x = i + terrainBounds.x();
            float h = heightAt(x, y);
            float slope = std::clamp((west + previous[i] - 2 * h) * 90.f, -17.f, 17.f);
            previous[i] = west = h;
            float green = std::clamp((h - .17f) * 1.12f, 0.f, 1.f);
            float edge = x - 908 + 68 * noise(x / 90, y / 108) + 20 * noise(x / 23, y / 25) +
                         8 * noise(x / 8, y / 7) + 3 * noise(x / 3, y / 3);
            for (size_t theme = 0; theme < std::size(reliefPalettes); ++theme) {
                const auto &[land, hills, water, shadeScale] = reliefPalettes[theme];
                if (edge > 0) {
                    lines[theme][i] = water.rgb();
                    continue;
                }
                const float shade = shadeScale * green * slope;
                auto channel = [&](int a, int b) { return qBound(0, int(a + (b - a) * green + shade), 255); };
                lines[theme][i] = qRgb(channel(land.red(), hills.red()), channel(land.green(), hills.green()),
                                       channel(land.blue(), hills.blue()));
            }
        }
    }
    return tiles;
}

const std::shared_future<ReliefTiles> &reliefCache() {
    static const auto cache = std::async(std::launch::async, relief).share();
    return cache;
}

// Subdivide the watercourses into smaller bends, keeping confluences fixed.
void water(QPainter &p, const Array<QPointF> &course, double width) {
    Array<QPointF> bank = course;
    for (int level = 0; level < 5; ++level) {
        Array<QPointF> bends;
        for (int i = 1; i < bank.size(); ++i) {
            auto a = bank[i - 1], b = bank[i], d = b - a, m = (a + b) / 2;
            bends.push_back(a);
            bends.push_back(m + QPointF(-d.y(), d.x()) * (.16 * noise(m.x() / 7, m.y() / 7)));
        }
        bends.push_back(bank.back());
        bank = std::move(bends);
    }
    auto pen = p.pen();
    pen.setWidthF(width);
    p.setPen(pen);
    p.drawPolyline(bank.begin(), bank.size());
}
} // namespace

void prepareTerrain() { reliefCache(); }

void drawTerrain(QPainter &p, const QRectF &area, bool dark) {
    const auto &tile = reliefCache().get().images[dark];
    p.save();
    p.fillRect(area, dark ? QColor("#272c36") : QColor("#f5f3eb"));
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.drawImage(terrainBounds.topLeft(), tile);
    const QColor waterColor = reliefPalettes[dark ? 1 : 0].water;
    p.setPen(QPen(waterColor, 1, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    water(p,
          {{-590, 148},
           {34, 245},
           {147, 255},
           {206, 288},
           {291, 277},
           {366, 258},
           {466, 301},
           {559, 309},
           {630, 338},
           {695, 378},
           {806, 361},
           {972, 400}},
          4.6);
    water(p,
          {{-250, 473},
           {4, 394},
           {121, 429},
           {184, 414},
           {284, 469},
           {369, 489},
           {442, 471},
           {547, 499},
           {644, 472},
           {702, 487},
           {755, 478},
           {874, 522},
           {988, 499}},
          6);
    water(p, {{630, 338}, {626, 379}, {589, 412}, {549, 429}, {547, 499}}, 2.6);
    water(p, {{407, -330}, {443, 32}, {379, 96}, {344, 153}, {366, 196}, {366, 258}}, 2.2);
    water(p, {{200, 799}, {261, 608}, {286, 542}, {284, 469}}, 2.6);
    water(p, {{822, -340}, {802, 77}, {854, 133}, {827, 197}, {784, 256}, {806, 361}}, 2.3);
    water(p, {{702, 487}, {771, 438}, {897, 468}, {980, 450}}, 3.5);
    water(p, {{547, 499}, {518, 585}, {561, 625}, {602, 721}, {681, 780}}, 2.2);
    water(p, {{291, 277}, {238, 226}, {169, 182}, {139, 121}, {86, 106}, {40, 54}}, 1.7);
    p.restore();
}
