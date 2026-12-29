#include "Graph.h"

void Graph::insertVertex(const Region &region) {
    vertices.append({region, nullptr});
}

bool Graph::updateVertex(int u, const Region &region) {
    if (!valid(u)) return false;
    vertices[u].data = region;
    return true;
}

int Graph::degree(int u) const {
    int count = 0;
    for (const EdgeNode *p = first(u); p; p = p->next)
        ++count;
    return count;
}

const EdgeNode *Graph::findEdge(int u, int v) const {
    if (!valid(u) || !valid(v)) return nullptr;
    for (const EdgeNode *p = first(u); p; p = p->next)
        if (p->adjvex == v) return p;
    return nullptr;
}

// 邻接链表按录入次序排列。新增时尾插，编辑端点时保留原顺序。
void Graph::insertArc(int u, int v, int length, int risk, int order, bool forward) {
    EdgeNode *prev = nullptr;
    EdgeNode *p = vertices[u].first;
    while (p && p->order < order) {
        prev = p;
        p = p->next;
    }
    EdgeNode *node = new EdgeNode{v, length, risk, order, forward, p};
    if (prev)
        prev->next = node;
    else
        vertices[u].first = node;
}

bool Graph::validRoad(const Road &r) const {
    return valid(r.a) && valid(r.b) && r.a != r.b && r.length > 0 && r.risk >= 0;
}

bool Graph::insertEdge(const Road &r) {
    if (!validRoad(r) || findEdge(r.a, r.b)) return false;
    insertArc(r.a, r.b, r.length, r.risk, nextOrder, true);
    insertArc(r.b, r.a, r.length, r.risk, nextOrder, false);
    ++nextOrder;
    return true;
}

// 删除单链表结点。若删除首结点，直接修改顶点的首边指针。
void Graph::removeArc(int u, int v) {
    EdgeNode *prev = nullptr;
    EdgeNode *p = vertices[u].first;
    while (p && p->adjvex != v) {
        prev = p;
        p = p->next;
    }
    if (!p) return;
    if (prev)
        prev->next = p->next;
    else
        vertices[u].first = p->next;
    delete p;
}

bool Graph::removeEdge(int u, int v) {
    if (!findEdge(u, v)) return false;
    removeArc(u, v);
    removeArc(v, u);
    return true;
}

bool Graph::updateEdge(int u, int v, const Road &r) {
    const EdgeNode *old = findEdge(u, v);
    if (!old || !validRoad(r)) return false;
    const EdgeNode *other = findEdge(r.a, r.b);
    if (other && other->order != old->order) return false;

    int order = old->order;
    removeEdge(u, v);
    insertArc(r.a, r.b, r.length, r.risk, order, true);
    insertArc(r.b, r.a, r.length, r.risk, order, false);
    return true;
}

bool Graph::removeVertex(int u) {
    if (!valid(u)) return false;
    // 先删掉所有关联边，再从顶点表中删除地域。
    while (vertices[u].first)
        removeEdge(u, vertices[u].first->adjvex);
    vertices.remove(u);

    // 顺序表中原来位于 u 之后的地域都向前移动了一位。
    for (int i = 0; i < vertexCount(); ++i)
        for (EdgeNode *p = vertices[i].first; p; p = p->next)
            if (p->adjvex > u) --p->adjvex;
    return true;
}

void Graph::clear() {
    for (int i = 0; i < vertexCount(); ++i) {
        EdgeNode *p = vertices[i].first;
        while (p) {
            EdgeNode *next = p->next;
            delete p;
            p = next;
        }
    }
    vertices.clear();
    nextOrder = 0;
}
