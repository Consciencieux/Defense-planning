#pragma once
#include <algorithm>
#include <stop_token>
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

    int findRoad(int a, int b, int except = -1) const {
        const std::pair<int, int> key = std::minmax(a, b);
        for (int i = 0; i < int(roads.size()); ++i)
            if (i != except && roads[i].endpoints() == key) return i;
        return -1;
    }

    void build() {
        adj = Array<Array<Arc>>(regions.size());
        for (int i = 0; i < int(roads.size()); ++i) {
            auto [a, b, length, risk] = roads[i];
            adj[a].push_back({b, i});
            adj[b].push_back({a, i});
        }
    }
};

enum Mode { Distance, Risk, Supply, Network, Site };
struct Step {
    int vertex;
    long long value;
    Array<int> edges;
};
struct Result {
    int vertex = -1;
    long long value = 0;
    Array<int> edges;
    Array<Step> steps;
    Array<int> disconnected; // 道路建设时，最大连通分量以外的地域
};
Result plan(const Graph &, Mode, int start, int end, const Array<int> &candidates = {},
            std::stop_token stop = {});
