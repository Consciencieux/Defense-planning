#pragma once
#include "SeqList.h"
#include <string>

struct Region {
    std::string name;
    int supply = 0;
    double x = 0, y = 0;
};

// 一条无向道路在两个端点各有一个边结点。
struct EdgeNode {
    int adjvex;
    int length, risk;
    int order;    // 录入次序，等长时先选先录入的道路
    bool forward; // 从录入的起点出发，供保存和地图显示使用
    EdgeNode *next;
};

struct Vertex {
    Region data;
    EdgeNode *first = nullptr;
};

// 从邻接表提取的一条完整道路。
struct Road {
    int a, b, length, risk;
    int order = 0;
};

class Graph {
    SeqList<Vertex> vertices;
    int nextOrder = 0;

    void insertArc(int u, int v, int length, int risk, int order, bool forward); // 在 u 的邻接链表中插入指向 v 的单个边结点。
    void removeArc(int u, int v);                                                // 从 u 的邻接链表删除指向 v 的边结点。
    bool validRoad(const Road &r) const;                                         // 检查端点和边权是否合法。

public:
    Graph() = default;
    ~Graph() { clear(); }
    Graph(const Graph &) = delete;
    Graph &operator=(const Graph &) = delete;

    int vertexCount() const { return vertices.size(); }
    bool valid(int u) const { return u >= 0 && u < vertexCount(); }
    const Region &region(int u) const { return vertices[u].data; }
    const EdgeNode *first(int u) const { return vertices[u].first; } // 返回首边指针，无邻接边时为空。
    int degree(int u) const;                                         // 统计顶点 u 的邻接边数。
    const EdgeNode *findEdge(int u, int v) const;                    // 查找 u 至 v 的边结点，不存在时返回空指针。

    void insertVertex(const Region &region);        // 将地域加入顶点顺序表。
    bool updateVertex(int u, const Region &region); // 修改顶点资料，不改变邻接关系。
    bool removeVertex(int u);                       // 删除顶点及关联边，调整后续顶点下标。
    bool insertEdge(const Road &r);                 // 插入无向边，非法或重复时返回 false。
    bool updateEdge(int u, int v, const Road &r);   // 以新边替换旧边 u-v，保留录入次序。
    bool removeEdge(int u, int v);                  // 同时删除无向边两端的边结点。
    void clear();                                   // 释放全部边结点并清空顶点表。
};
