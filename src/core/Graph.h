#pragma once
#include <algorithm>
#include <utility>
#include <string>
#include "Array.h"

struct Region {
    std::string name;
    int supply;
};
struct Road {
    int a, b, length, risk;

    std::pair<int, int> endpoints() const { return std::minmax(a, b); }
};
struct Arc {
    int to, edge;
};

// 道路只保存一份，两个方向的邻接项指向同一条道路。
struct Graph {
    Array<Region> regions;
    Array<Road> roads;
    Array<Array<Arc>> adj;

    int findRoad(int a, int b, int except = -1) const;
    void build();
    void setRegion(int row, Region region);
    void removeRegion(int row);
    void setRoad(int row, Road road);
    void insertRoad(int row, Road road);
    void removeRoad(int row);
};
