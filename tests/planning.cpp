#include "algorithms/Algorithms.h"
#include <cstdlib>
#include <iostream>

static void check(bool ok, const char *test) {
    if (!ok) {
        std::cerr << test << '\n';
        std::exit(1);
    }
}

static void compare(const PathResult &plain, const PathResult &demo, long long expected) {
    check(!plain.best.vertices.empty() && !demo.best.vertices.empty(), "successful plan");
    check(plain.steps.empty() && !demo.steps.empty(), "optional playback");
    check(plain.best.value == expected && demo.best.value == expected, "objective");
    check(plain.best.vertices.size() == demo.best.vertices.size(), "same route length");
    for (int i = 0; i < plain.best.vertices.size(); ++i)
        check(plain.best.vertices[i] == demo.best.vertices[i], "same route");
}

int main() {
    Graph g;
    for (int supply : {2, 3, 8, 1}) g.insertVertex({"", supply});
    for (Road road : {Road{0, 1, 1, 6}, {1, 3, 1, 4}, {0, 2, 5, 1}, {2, 3, 6, 0}, {1, 2, 2, 5}})
        check(g.insertEdge(road), "insert road");
    compare(dijkstra(g, 0, 3, false), dijkstra(g, 0, 3, false, true), 2);
    compare(dijkstra(g, 0, 3, true), dijkstra(g, 0, 3, true, true), 1);
    compare(maxSupply(g, 0, 3), maxSupply(g, 0, 3, true), 14);
    auto tree = kruskal(g, true);
    check(tree.connected && tree.tree.length == 4 && tree.steps.size() == 3 &&
              tree.steps[0].edges.size() == 1 && kruskal(g).steps.empty(),
          "spanning tree replay");
    SeqList<int> sites;
    for (int v : {0, 2, 3}) sites.append(v);
    auto center = floyd(g, sites);
    auto path = center.path(0, 2);
    check(center.winners.size() == 2 && center.winners[1] == 3 && center.winners[0] == 0 && center.minimum == 5 &&
              path.size() == 3 && path[0] == 0 && path[1] == 1 && path[2] == 2 && center.sites.size() == 3,
          "site via non-candidate");
    std::stop_source canceled;
    canceled.request_stop();
    check(maxSupply(g, 0, 3, true, canceled.get_token()).best.vertices.empty(), "cancel supply");

    check(dijkstra(g, 3, 0, false).best.value == 2, "reverse route");
    check(!g.insertEdge({1, 0, 2, 1}) && !g.insertEdge({2, 2, 1, 1}) &&
              !g.updateEdge(1, 0, {3, 2, 1, 1}) && g.degree(1) == 3,
          "reject invalid edits");
    check(g.updateEdge(1, 0, {3, 0, 8, 0}) && !g.findEdge(0, 1) && !g.findEdge(1, 0) &&
              g.first(0)->adjvex == 3 && g.first(3)->length == 8,
          "change endpoints");
    check(g.removeEdge(3, 1) && !g.findEdge(1, 3) && g.degree(3) == 2, "unlink middle");
    check(g.removeVertex(2) && g.vertexCount() == 3 && g.degree(1) == 0 &&
              g.findEdge(2, 0) && g.findEdge(0, 2) && g.degree(2) == 1,
          "delete incident edges");

    g.clear();
    g.insertVertex({});
    check(kruskal(g).connected && maxSupply(g, 0, 0).best.vertices.size() == 1, "single vertex");
    for (int i = 1; i < 4; ++i) g.insertVertex({});
    check(dijkstra(g, 0, 3, false).best.vertices.empty() && maxSupply(g, 0, 3).best.vertices.empty() &&
              !kruskal(g).connected && floyd(g, sites).winners.empty(),
          "disconnected");
    g.insertEdge({2, 3, 1, 0});
    auto outside = kruskal(g).disconnected;
    check(outside.size() == 2 && outside[0] == 0 && outside[1] == 1, "largest component");
    g.insertEdge({1, 0, 1, 0});
    outside = kruskal(g).disconnected;
    check(outside.size() == 2 && outside[0] == 2 && outside[1] == 3, "component tie");
    sites.remove(0);
    check(floyd(g, sites).winners.size() == 2, "site tie");
    check(maxSupply(g, 0, 1).best.vertices.size() == 2, "zero supply");

    g.clear();
    g.insertVertex({});
    for (int i = 1; i <= 32; ++i) {
        g.insertVertex({});
        g.insertEdge({0, i, 1, 0});
    }
    auto route = dijkstra(g, 0, 32, false, true);
    tree = kruskal(g);
    check(route.best.value == 1 && route.steps.size() == 33 &&
              tree.connected && tree.tree.length == 32 && tree.tree.edges.size() == 32,
          "star");
    for (int i = 0; i < 32; ++i)
        check(tree.tree.edges[i].order == i, "equal length road order");
}
