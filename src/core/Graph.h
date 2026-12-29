#pragma once
#include "Array.h"

struct Region {
    Array<char> name;
    int supply = 0;

    Region() = default;
    Region(const char *text, int amount, int bytes) : name(bytes), supply(amount) {
        for (int i = 0; i < bytes; ++i) name[i] = text[i];
    }
    template <int N>
    Region(const char (&text)[N], int amount) : Region(text, amount, N - 1) {}
};
struct Road {
    int a, b, length, risk;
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
