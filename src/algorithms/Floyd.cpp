#include "Algorithms.h"

// 固定终点，每次按下一站矩阵前进一步。
SeqList<int> SiteResult::path(int start, int end) const {
    SeqList<int> vertices;
    if (start < 0 || start >= next.size() || end < 0 || end >= next.size()) return vertices;
    if (start != end && next[start][end] == -1) return vertices;
    int u = start;
    vertices.append(u);
    while (u != end) {
        u = next[u][end];
        vertices.append(u);
    }
    return vertices;
}

SiteResult floyd(const Graph &g, const SeqList<int> &candidates) {
    for (int i = 0; i < candidates.size(); ++i)
        if (!g.valid(candidates[i])) return {};

    int n = g.vertexCount();
    const long long infinity = 1LL << 60;
    SeqList<SeqList<long long>> dist;
    SiteResult result;
    SeqList<SeqList<int>> &next = result.next;

    // 初始时只允许走直达道路，-1 表示没有下一站。
    for (int i = 0; i < n; ++i) {
        SeqList<long long> distances;
        SeqList<int> hops;
        for (int j = 0; j < n; ++j) {
            distances.append(i == j ? 0 : infinity);
            hops.append(-1);
        }
        dist.append(distances);
        next.append(hops);
        for (const EdgeNode *p = g.first(i); p; p = p->next) {
            dist[i][p->adjvex] = p->length;
            next[i][p->adjvex] = p->adjvex;
        }
    }

    // 第 k 轮允许经过顶点 0 到 k 中转，包括未入选的地域。
    for (int k = 0; k < n; ++k)
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j)
                if (dist[i][k] + dist[k][j] < dist[i][j]) {
                    dist[i][j] = dist[i][k] + dist[k][j];
                    next[i][j] = next[i][k];
                }

    // 只对候选地求和，记录所有并列最小的方案。
    for (int i = 0; i < candidates.size(); ++i) {
        int u = candidates[i];
        long long sum = 0;
        for (int j = 0; j < candidates.size(); ++j) {
            int v = candidates[j];
            if (dist[u][v] == infinity) return {};
            sum += dist[u][v];
        }
        result.sites.append({u, sum});
        if (result.winners.empty() || sum < result.minimum) {
            result.minimum = sum;
            result.winners.clear();
        }
        if (sum == result.minimum) result.winners.append(u);
    }
    return result;
}
