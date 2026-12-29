#include "core/Graph.h"
#include <iostream>

int main() {
    // 三种路径目标分别走不同路线，选址可借道候选集外的顶点。
    Graph g{{{"A", 2}, {"B", 3}, {"C", 8}, {"D", 1}},
            {{0, 1, 1, 6}, {1, 3, 1, 4}, {0, 2, 5, 1}, {2, 3, 6, 0}, {1, 2, 2, 5}},
            {}};
    g.build();
    auto check = [](bool ok, const char *test) {
        if (!ok) {
            std::cerr << test << '\n';
            std::exit(1);
        }
    };
    check(g.findRoad(1, 0) == 0, "undirected edge lookup");
    check(g.findRoad(0, 1, 0) == -1, "ignore current edge when editing");
    check(g.findRoad(0, 3) == -1, "missing edge");
    check(plan(g, Distance, 0, 3).value == 2, "distance");
    check(plan(g, Risk, 0, 3).value == 1, "risk");
    check(plan(g, Supply, 0, 3).value == 14, "supply");
    check(plan(g, Network, 0, 0).value == 4, "tree");
    auto center = plan(g, Site, 0, 0, {0, 2, 3});
    check(center.value == 5 && center.edges.size() == 3, "site");
    Graph copy = g;
    g.roads.clear();
    g.build();
    for (auto m : {Distance, Risk, Supply, Network, Site})
        check(plan(g, m, 0, 3, {0, 3}).vertex == -1, "disconnected");
    check(plan(copy, Distance, 0, 3).value == 2, "independent graph snapshot");
    g.roads = {{2, 3, 1, 0}};
    g.build();
    auto outside = plan(g, Network, 0, 0).disconnected;
    check(outside.size() == 2 && outside.contains(0) && outside.contains(1), "largest component");
    g.roads.push_back({1, 0, 1, 0});
    g.build();
    outside = plan(g, Network, 0, 0).disconnected;
    check(outside.size() == 2 && outside.contains(2) && outside.contains(3), "component tie");

    Graph fan;
    for (int i = 0; i <= 32; ++i) fan.regions.push_back({"", 1});
    for (int i = 32; i > 0; --i) fan.roads.push_back({0, i, 1, 0});
    fan.build();
    auto route = plan(fan, Distance, 0, 32);
    auto tree = plan(fan, Network, 0, 0);
    check(route.steps.size() == 33 && tree.edges.size() == 32, "heap growth");
    for (int i = 0; i < 32; ++i) {
        check(route.steps[i + 1].vertex == i + 1, "equal distance vertex order");
        check(tree.edges[i] == i, "equal length road order");
    }
}
