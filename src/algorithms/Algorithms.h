#pragma once
#include "structures/Graph.h"
#include <stop_token>

struct Path {
    SeqList<int> vertices; // 从起点到终点的顶点序列
    long long value = 0;   // 按查询目标累计里程、危险或补给
};

struct PathResult {
    Path best;           // 找不到路径时顶点序列为空
    SeqList<Path> steps; // Dijkstra 确定的路径或回溯中找到的更优解
};

struct SpanningTree {
    SeqList<Road> edges;
    long long length = 0;
};

struct ConstructionResult {
    bool connected = false;
    SpanningTree tree;
    SeqList<SpanningTree> steps;
    SeqList<int> disconnected; // 最大连通分量之外的地域
};

struct Site {
    int vertex;
    long long sum;
};

struct SiteResult {
    SeqList<Site> sites;
    SeqList<int> winners; // 可有并列最优解，无解时为空
    long long minimum = 0;
    SeqList<SeqList<int>> next;                  // next[i][j] 是从 i 到 j 的下一站
    SeqList<int> path(int start, int end) const; // 按下一站矩阵还原路径，不可达时返回空表。
};

PathResult dijkstra(const Graph &g, int start, int end, bool byRisk, bool replay = false); // Dijkstra 单源最短路；byRisk 为真时使用危险值，否则使用里程。
PathResult maxSupply(const Graph &g, int start, int end, bool replay = false,
                     std::stop_token stop = {});                  // 回溯搜索；replay 记录中间结果，stop 用于取消计算。
ConstructionResult kruskal(const Graph &g, bool replay = false);  // 最小生成树；不连通时返回连通情况及相关顶点。
SiteResult floyd(const Graph &g, const SeqList<int> &candidates); // Floyd 全源最短路及候选方案结果。
