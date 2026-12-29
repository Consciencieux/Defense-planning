#include "algorithms/Plan.h"
#include "core/MinHeap.h"

namespace {
constexpr long long INF = 1LL << 60;

// 里程和危险值都是非负边权，可用同一套 Dijkstra 算法。
// d 保存当前最优值，prev 保存前驱地域及道路。
Result shortest(const Graph &g, int s, int t, bool risk, bool replay) {
    Result r;
    Array<long long> d(g.adj.size(), INF);
    Array<Arc> prev(g.adj.size());
    MinHeap heap;
    d[s] = 0;
    heap.push({0, s});
    while (!heap.empty()) {
        auto [cost, u] = heap.pop();
        // 更新距离时直接入堆，旧记录出堆后跳过。
        if (cost != d[u]) continue;
        // 正常查询只在抵达终点时还原路径。
        if (replay || u == t) {
            Array<int> path;
            // 前驱从终点方向向起点回溯，随后反转边序得到正向路径。
            for (int i = u; i != s; i = prev[i].to)
                path.push_back(prev[i].edge);
            for (int i = 0, j = path.size() - 1; i < j; ++i, --j)
                std::swap(path[i], path[j]);
            if (u == t) {
                r.vertex = t;
                r.value = cost;
                r.edges = std::move(path);
                if (replay) r.steps.push_back({u, cost, r.edges});
                break;
            }
            r.steps.push_back({u, cost, std::move(path)});
        }
        for (auto [v, i] : g.adj[u]) {
            auto &e = g.roads[i];
            auto next = cost + (risk ? e.risk : e.length);
            if (next < d[v]) {
                d[v] = next;
                prev[v] = {u, i};
                heap.push({next, v});
            }
        }
    }
    return r;
}

// 排除路径上已访问的地域，用广度优先遍历估计剩余补给上限。
// 到达终点后不再扩展，因为路径必须在终点结束。
long long remainingSupply(const Graph &g, int start, int target, Array<bool> seen) {
    Array<int> queue;
    queue.push_back(start);
    seen[start] = true;
    long long total = 0;
    // 队首用递增下标模拟出队，避免反复移动数组前部元素。
    for (int head = 0; head < queue.size(); ++head) {
        int u = queue[head];
        if (u == target) continue;
        for (auto [v, edge] : g.adj[u]) {
            if (seen[v]) continue;
            seen[v] = true;
            total += g.regions[v].supply;
            queue.push_back(v);
        }
    }
    return seen[target] ? total : -1;
}

struct SupplySearch {
    const Graph &graph;
    int target;
    bool replay;
    std::stop_token stop;
    Array<bool> used;
    Array<int> path;
    Result best;

    void visit(int u, long long sum) {
        if (stop.stop_requested()) return;
        sum += graph.regions[u].supply;
        if (u == target) {
            if (best.vertex < 0 || sum > best.value) {
                best.vertex = target;
                best.value = sum;
                best.edges = path;
                if (replay) best.steps.push_back({target, sum, path});
            }
            return;
        }
        long long remaining = remainingSupply(graph, u, target, used);
        // 终点不可达，或者把所有可达补给都计入也无法超过最优值时剪枝。
        if (remaining < 0 || (best.vertex >= 0 && sum + remaining <= best.value)) return;

        // 递归返回时恢复路径和访问标记，让其他分支可以经过同一地域。
        used[u] = true;
        for (auto [v, edge] : graph.adj[u]) {
            if (used[v]) continue;
            path.push_back(edge);
            visit(v, sum);
            path.pop_back();
        }
        used[u] = false;
    }
};

// Kruskal 用并查集判断新边是否成环。
Result network(const Graph &g, bool replay) {
    Result r;
    Array<int> parent(g.adj.size());
    for (int i = 0; i < parent.size(); ++i) parent[i] = i;
    MinHeap order;
    for (int i = 0; i < g.roads.size(); ++i) order.push({g.roads[i].length, i});
    auto root = [&](int x) {
        // 路径压缩，沿途节点指向更靠近根的节点。
        while (parent[x] != x) {
            parent[x] = parent[parent[x]];
            x = parent[x];
        }
        return x;
    };
    while (!order.empty()) {
        int i = order.pop().index;
        auto e = g.roads[i];
        int a = root(e.a), b = root(e.b);
        // 两端已连通时加边会成环，否则合并两个连通分量。
        if (a == b) continue;
        parent[a] = b;
        r.edges.push_back(i);
        r.value += e.length;
        if (replay) r.steps.push_back({e.b, r.value, r.edges});
    }
    // 无环边数达到 V-1 即表示生成树覆盖全部顶点。
    if (r.edges.size() + 1 == g.adj.size()) {
        r.vertex = 0;
        return r;
    }

    // 复用并查集找出需要接入主路网的地域。分量等大时优先保留编号最小的地域所在组。
    Array<int> sizes(parent.size());
    for (int i = 0; i < parent.size(); ++i) ++sizes[root(i)];
    int largest = root(0);
    for (int i = 1; i < parent.size(); ++i)
        if (sizes[root(i)] > sizes[largest]) largest = root(i);
    for (int i = 0; i < parent.size(); ++i)
        if (root(i) != largest) r.disconnected.push_back(i);
    return r;
}

// Floyd 求所有地域之间的最短距离，允许经过候选集合外的地域。
// first 记录每条最短路径的首条道路，用于还原营址到各候选地的路线。
Result site(const Graph &g, const Array<int> &candidates) {
    int n = int(g.adj.size());
    // 距离矩阵初始为无穷大，只有自身和直接相连的顶点先获得有限距离。
    Array d(n, Array<long long>(n, INF));
    Array first(n, Array<int>(n, -1));
    for (int u = 0; u < n; ++u) {
        d[u][u] = 0;
        for (auto [v, i] : g.adj[u]) {
            d[u][v] = g.roads[i].length;
            first[u][v] = i;
        }
    }
    // 依次允许地域 k 作为中转点，尝试缩短每对地域之间的距离。
    for (int k = 0; k < n; ++k)
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j)
                if (d[i][k] + d[k][j] < d[i][j]) {
                    d[i][j] = d[i][k] + d[k][j];
                    first[i][j] = first[i][k];
                }
    Result r;
    // 比较每个候选地到其余候选地的距离之和。
    for (int u : candidates) {
        long long total = 0;
        Array<int> edges;
        for (int v : candidates) {
            if (d[u][v] == INF) return {};
            total += d[u][v];
            for (int x = u; x != v;) {
                int i = first[x][v];
                if (!edges.contains(i)) edges.push_back(i);
                auto e = g.roads[i];
                x = e.a == x ? e.b : e.a;
            }
        }
        if (r.vertex < 0 || total < r.value) {
            r.vertex = u;
            r.value = total;
            r.edges = edges;
        }
        r.sites.push_back({u, total, std::move(edges)});
    }
    return r;
}
} // namespace
Result plan(const Graph &g, Mode mode, int s, int t, const Array<int> &candidates,
            bool replay, std::stop_token stop) {
    if (g.adj.empty()) return {};
    if (mode == Network) return network(g, replay);
    if (mode == Site) return site(g, candidates);
    if (mode == Supply) {
        SupplySearch search{g, t, replay, stop, Array<bool>(g.adj.size()), {}, {}};
        search.visit(s, 0);
        return std::move(search.best);
    }
    return shortest(g, s, t, mode == Risk, replay);
}
