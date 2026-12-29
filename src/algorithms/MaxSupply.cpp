#include "Algorithms.h"

// 在剩余路网中做 BFS。每个地域至多入队一次，顺序队列容量取顶点数即可。
static long long remainingSupply(const Graph &g, int u, int end, const bool visited[]) {
    int n = g.vertexCount();
    bool *seen = new bool[n];
    for (int i = 0; i < n; ++i) seen[i] = visited[i];
    int *queue = new int[n];
    int front = 0, rear = 0;
    queue[rear++] = u;
    seen[u] = true;
    long long sum = 0;
    while (front < rear) {
        int v = queue[front++];
        if (v == end) continue; // 路径到终点就结束，不能再从这里出发。
        for (const EdgeNode *p = g.first(v); p; p = p->next) {
            int w = p->adjvex;
            if (!seen[w]) {
                seen[w] = true;
                queue[rear++] = w;
                sum += g.region(w).supply;
            }
        }
    }
    if (!seen[end]) sum = -1;
    delete[] seen;
    delete[] queue;
    return sum;
}

// 同一次搜索的各层递归共用访问标记、当前路径和最优解。
struct SupplySearch {
    const Graph &g;
    int end;
    bool replay;
    std::stop_token stop;
    bool *visited;
    SeqList<int> path;
    PathResult result;

    void dfs(int u, long long sum) {
        visited[u] = true;
        path.append(u);
        sum += g.region(u).supply;

        if (u == end) {
            if (result.best.vertices.empty() || sum > result.best.value) {
                result.best = {path, sum};
                if (replay) result.steps.append(result.best);
            }
        } else {
            // 所有补给非负。即使取走全部可达补给仍不能超过最优解，就剪枝。
            long long remaining = remainingSupply(g, u, end, visited);
            if (remaining >= 0 && (result.best.vertices.empty() || sum + remaining > result.best.value)) {
                for (const EdgeNode *p = g.first(u); p; p = p->next) {
                    if (stop.stop_requested()) break;
                    if (!visited[p->adjvex]) dfs(p->adjvex, sum);
                }
            }
        }

        // 回溯到上一层，其他分支仍可经过 u。
        path.remove(path.size() - 1);
        visited[u] = false;
    }
};

PathResult maxSupply(const Graph &g, int start, int end, bool replay, std::stop_token stop) {
    if (!g.valid(start) || !g.valid(end) || stop.stop_requested()) return {};
    bool *visited = new bool[g.vertexCount()]{};
    SupplySearch search{g, end, replay, stop, visited, {}, {}};
    search.dfs(start, 0);
    delete[] visited;
    if (stop.stop_requested()) return {};
    return search.result;
}
