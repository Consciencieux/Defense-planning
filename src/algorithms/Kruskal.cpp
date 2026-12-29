#include "Algorithms.h"
#include "structures/MinHeap.h"

// 并查集采用双亲表示法，根结点的双亲指向自身。
static int findRoot(const int parent[], int v) {
    while (parent[v] != v) v = parent[v];
    return v;
}

// 路网不连通时，地图提示用户连接最大分量之外的地域。
static SeqList<int> outsideLargest(const int parent[], int n) {
    int *size = new int[n]{};
    for (int i = 0; i < n; ++i)
        ++size[findRoot(parent, i)];
    int largest = findRoot(parent, 0);
    for (int i = 1; i < n; ++i) {
        int root = findRoot(parent, i);
        if (size[root] > size[largest]) largest = root;
    }
    SeqList<int> outside;
    for (int i = 0; i < n; ++i)
        if (findRoot(parent, i) != largest) outside.append(i);
    delete[] size;
    return outside;
}

ConstructionResult kruskal(const Graph &g, bool replay) {
    ConstructionResult result;
    int n = g.vertexCount();
    if (n == 0) return result;

    // 每条无向边有两个边结点，只从编号较小的一端取一次。
    SeqList<Road> roads;
    for (int u = 0; u < n; ++u)
        for (const EdgeNode *p = g.first(u); p; p = p->next)
            if (u < p->adjvex)
                roads.append({u, p->adjvex, p->length, p->risk, p->order});

    MinHeap heap(roads);
    int *parent = new int[n];
    for (int i = 0; i < n; ++i) parent[i] = i;

    // 按里程从小到大选边，只合并两个不同的连通分量。
    while (!heap.empty() && result.tree.edges.size() < n - 1) {
        Road road = heap.removeMin();
        int a = findRoot(parent, road.a);
        int b = findRoot(parent, road.b);
        if (a == b) continue;
        parent[a] = b;
        result.tree.edges.append(road);
        result.tree.length += road.length;
        if (replay) result.steps.append(result.tree);
    }
    result.connected = result.tree.edges.size() == n - 1;
    if (!result.connected) result.disconnected = outsideLargest(parent, n);
    delete[] parent;
    return result;
}
