#include "Graph.h"

// 无向边按两端无序查找；编辑时 except 排除当前记录。
int Graph::findRoad(int a, int b, int except) const {
    for (int i = 0; i < roads.size(); ++i) {
        if (i == except) continue;
        const Road &road = roads[i];
        if ((road.a == a && road.b == b) || (road.a == b && road.b == a)) return i;
    }
    return -1;
}

void Graph::build() {
    adj = Array<Array<Arc>>(regions.size());
    // 无向道路保存一次，两个方向的邻接项引用同一个道路编号。
    for (int i = 0; i < roads.size(); ++i) {
        const auto &road = roads[i];
        adj[road.a].push_back({road.b, i});
        adj[road.b].push_back({road.a, i});
    }
}

// 新增时 row 为 -1，已有地域修改名称和补给不影响道路。
void Graph::setRegion(int row, Region region) {
    if (row < 0) {
        regions.push_back(std::move(region));
        adj.push_back({});
    } else
        regions[row] = std::move(region);
}

void Graph::removeRegion(int row) {
    regions.removeAt(row);
    // 略过相连道路，后续地域的编号依次前移。
    auto previous = std::move(roads);
    for (auto road : previous) {
        if (road.a == row || road.b == row) continue;
        if (road.a > row) --road.a;
        if (road.b > row) --road.b;
        roads.push_back(road);
    }
    build();
}

// 修改端点或调整边数组后统一重建邻接表，不单独修改两方向的邻接项。
void Graph::setRoad(int row, Road road) {
    if (row < 0)
        roads.push_back(road);
    else
        roads[row] = road;
    build();
}

void Graph::insertRoad(int row, Road road) {
    roads.insertAt(row, road);
    build();
}

void Graph::removeRoad(int row) {
    roads.removeAt(row);
    build();
}
