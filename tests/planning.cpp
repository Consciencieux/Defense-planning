#include "algorithms/Plan.h"
#include <iostream>

int main() {
    // 三种路径目标分别走不同路线，选址可借道候选集外的顶点。
    const Region cities[]{{"A", 2}, {"B", 3}, {"C", 8}, {"D", 1}};
    const Road roads[]{{0, 1, 1, 6}, {1, 3, 1, 4}, {0, 2, 5, 1}, {2, 3, 6, 0}, {1, 2, 2, 5}};
    Graph g{cities, roads, {}};
    g.build();
    auto check = [](bool ok, const char *test) {
        if (!ok) {
            std::cerr << test << '\n';
            std::exit(1);
        }
    };
    // 扩容时验证深拷贝，移动后的原数组仍能重新使用。
    Array<Region> records(cities);
    records.push_back(records[0]);
    records[0].name[0] = 'X';
    check(records[4].name[0] == 'A' && cities[0].name[0] == 'A', "deep copy during growth");
    Array<Region> moved = std::move(records);
    records.push_back({"Z", 1});
    check(moved.size() == 5 && records.size() == 1, "reuse moved array");

    check(g.findRoad(1, 0) == 0, "undirected edge lookup");
    check(g.findRoad(0, 1, 0) == -1, "ignore current edge when editing");
    check(g.findRoad(0, 3) == -1, "missing edge");
    check(plan(g, Distance, 0, 3).value == 2, "distance");
    check(plan(g, Risk, 0, 3).value == 1, "risk");
    check(plan(g, Supply, 0, 3).value == 14, "supply");
    check(plan(g, Network, 0, 0).value == 4, "tree");
    const int sites[]{0, 2, 3};
    auto center = plan(g, Site, 0, 0, sites);
    check(center.value == 5 && center.edges.size() == 3 && center.sites.size() == 3 && center.steps.empty(), "site comparison");
    // 演示与普通模式的最终结果必须一致，只有回放记录不同。
    for (auto mode : {Distance, Risk, Supply, Network}) {
        auto plain = plan(g, mode, 0, 3);
        auto demo = plan(g, mode, 0, 3, {}, true);
        check(plain.steps.empty() && !demo.steps.empty(), "optional playback");
        check(plain.value == demo.value && plain.edges.size() == demo.edges.size(), "same result");
        for (int i = 0; i < plain.edges.size(); ++i)
            check(plain.edges[i] == demo.edges[i], "same road sequence");
    }
    // 图的副本应保持独立，同时覆盖不连通和分量等大时的结果。
    Graph copy = g;
    g.roads.clear();
    g.build();
    const int ends[]{0, 3};
    for (auto m : {Distance, Risk, Supply, Network, Site})
        check(plan(g, m, 0, 3, ends).vertex == -1, "disconnected");
    check(plan(copy, Distance, 0, 3).value == 2, "independent graph snapshot");
    g.setRoad(-1, {2, 3, 1, 0});
    auto outside = plan(g, Network, 0, 0).disconnected;
    check(outside.size() == 2 && outside.contains(0) && outside.contains(1), "largest component");
    g.roads.push_back({1, 0, 1, 0});
    g.build();
    outside = plan(g, Network, 0, 0).disconnected;
    check(outside.size() == 2 && outside.contains(2) && outside.contains(3), "component tie");

    // 删除中间顶点后保留其他边的顺序，并调整端点和邻接表编号。
    const Region vertices[]{{"A", 0}, {"B", 0}, {"C", 0}, {"D", 0}, {"E", 0}};
    const Road edges[]{{0, 2, 1, 0}, {0, 1, 2, 0}, {2, 4, 3, 0}, {1, 3, 4, 0}, {4, 0, 5, 0}};
    Graph edited{vertices, edges, {}};
    edited.build();
    edited.removeRegion(1);
    check(edited.regions.size() == 4 && edited.regions[1].name.size() == 1 && edited.regions[1].name[0] == 'C', "vertex renumbering");
    check(edited.roads.size() == 3 && edited.findRoad(0, 1) == 0 &&
          edited.findRoad(1, 3) == 1 && edited.findRoad(3, 0) == 2, "edge renumbering");
    for (int v = 0; v < edited.adj.size(); ++v) {
        for (auto arc : edited.adj[v]) {
            check(arc.edge >= 0 && arc.edge < edited.roads.size(), "valid edge index");
            const auto &edge = edited.roads[arc.edge];
            check((edge.a == v && edge.b == arc.to) || (edge.b == v && edge.a == arc.to),
                  "adjacency follows edge endpoints");
        }
    }
    check(edited.adj[0].size() == 2 && edited.adj[1].size() == 2 &&
          edited.adj[2].empty() && edited.adj[3].size() == 2, "adjacency degrees");
    const Road removed = edited.roads[1];
    edited.removeRoad(1);
    check(edited.findRoad(3, 0) == 1 && edited.adj[1].size() == 1, "edge removal");
    edited.insertRoad(1, removed);
    check(edited.findRoad(1, 3) == 1 && edited.findRoad(3, 0) == 2 &&
          edited.adj[1].size() == 2, "edge restoration");

    // 超过堆初始容量并检查相同权值时的稳定取出顺序。
    Graph fan;
    for (int i = 0; i <= 32; ++i) fan.regions.push_back({"", 1});
    for (int i = 32; i > 0; --i) fan.roads.push_back({0, i, 1, 0});
    fan.build();
    auto route = plan(fan, Distance, 0, 32, {}, true);
    auto tree = plan(fan, Network, 0, 0);
    check(route.steps.size() == 33 && tree.edges.size() == 32, "heap growth");
    for (int i = 0; i < 32; ++i) {
        check(route.steps[i + 1].vertex == i + 1, "equal distance vertex order");
        check(tree.edges[i] == i, "equal length road order");
    }
}
