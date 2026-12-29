#include "Algorithms.h"

// 沿前驱从终点回到起点，再将顶点序列倒过来。
static Path restorePath(int start, int end, const int parent[], long long distance) {
    Path path;
    path.value = distance;
    for (int v = end; v != start; v = parent[v])
        path.vertices.append(v);
    path.vertices.append(start);
    int i = 0, j = path.vertices.size() - 1;
    while (i < j) {
        int temp = path.vertices[i];
        path.vertices[i] = path.vertices[j];
        path.vertices[j] = temp;
        ++i;
        --j;
    }
    return path;
}

// 两种边权均非负。每轮选出一个最短距离已经确定的顶点。
PathResult dijkstra(const Graph &g, int start, int end, bool byRisk, bool replay) {
    PathResult result;
    if (!g.valid(start) || !g.valid(end)) return result;
    const int n = g.vertexCount();
    const long long infinity = 1LL << 60;
    long long *dist = new long long[n];
    int *parent = new int[n];
    bool *fixed = new bool[n];
    for (int i = 0; i < n; ++i) {
        dist[i] = infinity;
        parent[i] = -1;
        fixed[i] = false;
    }
    dist[start] = 0;

    for (int k = 0; k < n; ++k) {
        // 顺序查找未确定顶点中距离最小的一个。
        int u = -1;
        long long minimum = infinity;
        for (int i = 0; i < n; ++i) {
            if (!fixed[i] && dist[i] < minimum) {
                minimum = dist[i];
                u = i;
            }
        }
        if (u == -1) break; // 剩余顶点均不可达
        fixed[u] = true;
        if (replay) result.steps.append(restorePath(start, u, parent, dist[u]));
        if (u == end) {
            result.best = restorePath(start, end, parent, dist[end]);
            break;
        }

        // 松弛：若经 u 到 v 更短，更新距离与前驱。
        for (const EdgeNode *p = g.first(u); p; p = p->next) {
            int v = p->adjvex;
            int weight = byRisk ? p->risk : p->length;
            if (!fixed[v] && dist[u] + weight < dist[v]) {
                dist[v] = dist[u] + weight;
                parent[v] = u;
            }
        }
    }
    delete[] dist;
    delete[] parent;
    delete[] fixed;
    return result;
}
