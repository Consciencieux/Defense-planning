#include "system/Records.h"
#include "algorithms/Algorithms.h"
#include <QtCore>

static void check(bool ok, const char *test) {
    if (!ok) qFatal("%s", test);
}

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    QStandardPaths::setTestModeEnabled(true);
    app.setApplicationName("Dazhou-test-" + QUuid::createUuid().toString(QUuid::Id128));
    QDir dir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));

    Records db;
    check(db.load().isEmpty() && db.login("admin", "admin123").isEmpty() && db.isAdmin(), "administrator login");
    User user;
    user.id = "test";
    user.name = "测试用户";
    user.gender = "未填写";
    user.home = "测试";
    check(db.saveUser(-1, user, "test123").ok() && db.searchUsers("测试").size() == 1, "create researcher");
    int row = db.findUser("test");
    check(row >= 0 && !db.saveUser(-1, user, "test123").ok(), "reject duplicate");
    user.name = "改名";
    check(db.saveUser(row, user, {}).ok() && db.users()[row].name == "改名", "update researcher");
    check(db.editLog(0, "修改记录").isEmpty() && db.searchLogs("修改记录", "admin").size() == 1, "edit and search log");
    check(db.removeLog(0).isEmpty() && db.searchLogs("修改记录").empty(), "delete log");
    check(!db.removeUser(0).isEmpty(), "administrator record protected");
    check(db.logout().isEmpty() && db.login("test", "test123").isEmpty() && !db.isAdmin(), "researcher login after edit");
    check(!db.removeUser(row).isEmpty() && !db.removeLog(0).isEmpty(), "researcher cannot manage records");
    check(db.logout().isEmpty() && db.login("admin", "admin123").isEmpty() &&
              db.removeUser(row).isEmpty() && db.findUser("test") < 0,
          "delete researcher");
    check(db.logout().isEmpty(), "logout administrator");
    check(!db.saveRegion(-1, {"未登录", 20, 100, 200}).ok(), "anonymous cannot edit records");
    check(db.login("zhou", "zhou123").isEmpty() && !db.isAdmin(), "first researcher login");
    check(!db.recordRoute(Network, 0, 1, 1).isEmpty(), "reject invalid route mode");

    const Graph &graph = db.graph();
    check(graph.vertexCount() == 12 && db.roadsInOrder().size() == 23, "initial map");
    const auto foundRegions = db.searchRegions("陇西");
    const auto displayRoads = db.roadsInOrder();
    const auto foundRoads = db.searchRoads(displayRoads, "陇西至玉门");
    check(foundRegions.size() == 1 && db.name(foundRegions[0]) == "陇西" &&
              foundRoads.size() == 1 && db.roadName(displayRoads[foundRoads[0]]) == "玉门 至 陇西",
          "region and reverse road search");
    check(db.validRouteInput(0, 1) && !db.validRouteInput(0, 0) &&
              !db.validRouteInput(-1, 1),
          "route input");
    SeqList<int> invalid;
    invalid.append(-1);
    check(db.pathMetrics(invalid).length == 0 && !db.recordSites(invalid, 0).isEmpty(),
          "invalid record indices");
    invalid.append(0); // 满足候选数量要求，单独检验下标约束。
    auto shortest = dijkstra(graph, 0, 11, false, true);
    auto supply = maxSupply(graph, 0, 11, true);
    check(shortest.best.value == 286 && shortest.steps[1].vertices[1] == 4 &&
              shortest.steps[2].vertices[1] == 1 && dijkstra(graph, 0, 11, true).best.value == 13,
          "routes");
    check(supply.steps.size() == 2 && supply.steps[0].value == 689 && supply.best.value == 743, "supply");
    SeqList<int> sites;
    for (int i = 0; i < 5; ++i) sites.append(i);
    check(db.validSiteInput(sites) && !db.validSiteInput({}) &&
              !db.validSiteInput(invalid),
          "site input");
    sites.append(sites[0]);
    check(!db.validSiteInput(sites), "duplicate candidate");
    sites.remove(sites.size() - 1);
    auto site = floyd(graph, sites);
    check(site.winners.size() == 1 && site.winners[0] == 1 && site.minimum == 470, "camp");
    check(kruskal(graph).tree.length == 756, "network");

    check(db.saveRegion(-1, {"新城", 20, 100, 200}).ok(), "create region");
    check(!db.saveRegion(-1, {"新城", 20, 100, 200}).ok(), "reject duplicate region");
    check(!kruskal(graph).connected, "isolated region");
    check(db.saveRoad({12, 11, 10, 1}).ok(), "create road");
    check(kruskal(graph).tree.length == 766, "new road");
    check(db.removeRegion(12).isEmpty(), "remove region");
    int logs = db.logs().size();

    // 用同名目录阻止写入，验证修改及自动日志一起撤回。
    check(dir.rename("dazhou.json", "original") && dir.mkdir("dazhou.json"), "block save");
    check(!db.removeRegion(3).isEmpty(), "save error");
    check(graph.vertexCount() == 12 && db.roadsInOrder().size() == 23 && db.name(3) == "幽州" &&
              db.logs().size() == logs,
          "restore");
    check(dir.rmdir("dazhou.json"), "unblock save");

    check(db.removeRegion(3).isEmpty(), "save region deletion");
    const Road original{0, 3, 0, 0};
    check(db.saveRoad({3, 0, 55, 2}, &original).ok(), "reverse road");
    Records restored;
    check(restored.load().isEmpty() && restored.login("admin", "admin123").isEmpty() && restored.isAdmin(), "reload");
    auto roads = restored.roadsInOrder();
    check(restored.graph().vertexCount() == 11 && roads.size() == 20 && restored.name(3) == "陇西" &&
              roads[1].a == 3 && roads[1].b == 0 && restored.graph().findEdge(0, 3)->length == 55 &&
              restored.logs()[1].account == "zhou",
          "region indices and log");
    // 同一数据约束也适用于从正式存档加载的记录。
    QFile file(dir.filePath("dazhou.json"));
    check(file.open(QIODevice::ReadOnly), "read test fixture");
    const auto originalFile = QJsonDocument::fromJson(file.readAll()).object();
    file.close();
    auto rejects = [&](const QJsonObject &object) {
        check(file.open(QIODevice::WriteOnly | QIODevice::Truncate), "write malformed fixture");
        const auto bytes = QJsonDocument(object).toJson();
        check(file.write(bytes) == bytes.size(), "write fixture");
        file.close();
        Records malformed;
        return !malformed.load().isEmpty();
    };
    auto malformed = originalFile;
    auto users = malformed["users"].toArray();
    users.append(users[0]);
    malformed["users"] = users;
    check(rejects(malformed), "reject duplicate stored user");
    malformed = originalFile;
    auto regions = malformed["regions"].toArray();
    auto region = regions[0].toArray();
    region[0] = "  ";
    regions[0] = region;
    malformed["regions"] = regions;
    check(rejects(malformed), "reject blank stored region");
    dir.removeRecursively();
}
