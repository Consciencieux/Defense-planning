#include "core/Graph.h"
#include "core/MinHeap.h"
#include <algorithm>
#include <numeric>

using namespace std;
namespace {
constexpr long long INF = 1LL << 60;

// 每次取出距离已确定的顶点，沿前驱链还原此时的最优路径。
Result shortest(const Graph &g, int s, int t, bool risk) {
    Result r;
    Array<long long> d(g.adj.size(), INF);
    Array<Arc> prev(g.adj.size());
    MinHeap heap;
    heap.push({d[s] = 0, s});
    while (!heap.empty()) {
        auto [cost, u] = heap.pop();
        if (cost != d[u]) continue;
        Array<int> path;
        for (int i = u; i != s; i = prev[i].to)
            path.push_back(prev[i].edge);
        reverse(path.begin(), path.end());
        r.steps.push_back({u, cost, path});
        if (u == t) {
            r.vertex = t;
            r.value = cost;
            r.edges = path;
            break;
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

// 回溯只访问简单路径。未访问区域的可达补给之和给出本分支的上界。
Result supply(const Graph &g, int s, int t, stop_token stop) {
    Result r;
    Array<bool> used(g.adj.size());
    Array<int> path;
    auto search = [&](auto &&self, int u, long long sum) -> void {
        if (stop.stop_requested()) return;
        sum += g.regions[u].supply;
        if (u == t) {
            if (r.vertex < 0 || sum > r.value) {
                r.vertex = t;
                r.value = sum;
                r.edges = path;
                r.steps.push_back({t, sum, path});
            }
            return;
        }
        auto seen = used;
        seen[u] = true;
        Array<int> q{u};
        long long upper = sum;
        for (int k = 0; k < q.size(); ++k) {
            if (q[k] == t) continue;
            for (auto arc : g.adj[q[k]]) {
                if (seen[arc.to]) continue;
                seen[arc.to] = true;
                upper += g.regions[arc.to].supply;
                q.push_back(arc.to);
            }
        }
        if (!seen[t] || (r.vertex >= 0 && upper <= r.value)) return;
        used[u] = true;
        for (auto [v, i] : g.adj[u]) {
            if (used[v]) continue;
            path.push_back(i);
            self(self, v, sum);
            path.pop_back();
        }
        used[u] = false;
    };
    search(search, s, 0);
    return r;
}

// Kruskal 用并查集判断新边是否成环。
Result network(const Graph &g) {
    Result r;
    Array<int> parent(g.adj.size());
    iota(parent.begin(), parent.end(), 0);
    MinHeap order;
    for (int i = 0; i < g.roads.size(); ++i) order.push({g.roads[i].length, i});
    auto root = [&](int x) {
        while (parent[x] != x) {
            parent[x] = parent[parent[x]];
            x = parent[x];
        }
        return x;
    };
    while (!order.empty()) {
        int i = order.pop().second;
        auto e = g.roads[i];
        int a = root(e.a), b = root(e.b);
        if (a == b) continue;
        parent[a] = b;
        r.edges.push_back(i);
        r.value += e.length;
        r.steps.push_back({e.b, r.value, r.edges});
    }
    if (r.edges.size() + 1 == g.adj.size()) r.vertex = 0;
    return r;
}

// Floyd 允许经过候选集合外的地域。first 记录最短路的第一条边。
Result site(const Graph &g, const Array<int> &candidates) {
    int n = int(g.adj.size());
    Array d(n, Array<long long>(n, INF));
    Array first(n, Array<int>(n, -1));
    for (int u = 0; u < n; ++u) {
        d[u][u] = 0;
        for (auto [v, i] : g.adj[u]) {
            d[u][v] = g.roads[i].length;
            first[u][v] = i;
        }
    }
    for (int k = 0; k < n; ++k)
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j)
                if (d[i][k] + d[k][j] < d[i][j]) {
                    d[i][j] = d[i][k] + d[k][j];
                    first[i][j] = first[i][k];
                }
    Result r;
    for (int u : candidates) {
        long long total = 0;
        Array<int> edges;
        for (int v : candidates) {
            if (d[u][v] == INF) return {};
            total += d[u][v];
            for (int x = u; x != v;) {
                int i = first[x][v];
                if (find(edges.begin(), edges.end(), i) == edges.end()) edges.push_back(i);
                auto e = g.roads[i];
                x = e.a == x ? e.b : e.a;
            }
        }
        r.steps.push_back({u, total, edges});
        if (r.vertex < 0 || total < r.value) {
            r.vertex = u;
            r.value = total;
            r.edges = edges;
        }
    }
    return r;
}
} // namespace
Result plan(const Graph &g, Mode mode, int s, int t, const Array<int> &candidates, stop_token stop) {
    if (g.adj.empty()) return {};
    if (mode == Network) return network(g);
    if (mode == Site) return site(g, candidates);
    if (mode == Supply) return supply(g, s, t, stop);
    return shortest(g, s, t, mode == Risk);
}
