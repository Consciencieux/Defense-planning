#pragma once
#include "core/Graph.h"
#include <stop_token>

enum Mode { Distance,
            Risk,
            Supply,
            Network,
            Site };
// 单帧结果：当前顶点、目标值及用于显示的边数组下标。
struct Step {
    int vertex;
    long long value;
    Array<int> edges;
};
// vertex 为 -1 表示没有有效结果；其余字段随查询类型解释。
struct Result {
    int vertex = -1;
    long long value = 0;
    Array<int> edges;
    // steps 只记录演示回放，sites 独立保存候选结果，供两种模式对比。
    Array<Step> steps;
    Array<Step> sites;
    Array<int> disconnected; // 道路建设时，最大连通分量以外的地域
};
// 统一调用入口，计算代码不依赖 Qt 控件或持久化模块。
Result plan(const Graph &, Mode, int start, int end, const Array<int> &candidates = {},
            bool replay = false, std::stop_token stop = {});
