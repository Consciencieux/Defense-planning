#pragma once
#include "core/Graph.h"
#include <stop_token>

enum Mode { Distance,
            Risk,
            Supply,
            Network,
            Site };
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
    Array<Step> sites;
    Array<int> disconnected; // 道路建设时，最大连通分量以外的地域
};
Result plan(const Graph &, Mode, int start, int end, const Array<int> &candidates = {},
            bool replay = false, std::stop_token stop = {});
