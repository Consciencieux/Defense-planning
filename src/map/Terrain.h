#pragma once
#include <QPainter>

inline constexpr QRect terrainBounds(-570, -320, 1900, 1280);

void prepareTerrain();
void drawTerrain(QPainter &painter, const QRectF &area, bool dark);
