#include "Store.h"
#include <QPasswordDigestor>
#include <QtCore>

// 使用系统应用数据目录，存档独立于程序包和工作目录。
static QString path() {
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/dazhou.json";
}
// 用 PBKDF2-SHA256 将密码与随机盐派生为定长摘要，用于登录比对。
static QString digest(QString password, QString salt) {
    return QString::fromLatin1(QPasswordDigestor::deriveKeyPbkdf2(QCryptographicHash::Sha256, password.toUtf8(),
                                                                  salt.toUtf8(), 120000, 32)
                                   .toHex());
}
void Store::setPassword(User &u, QString password) {
    auto salt = QUuid::createUuid().toString();
    u.salt = salt;
    u.hash = digest(password, salt);
}
bool Store::login(QString id, QString password) {
    for (auto &u : users)
        if (u.id == id && digest(password, u.salt) == u.hash) {
            account = id;
            admin = u.admin;
            return true;
        }
    return false;
}
QString Store::load() {
    // 演示始终从资源文件初始化；正式环境仅在没有本地存档时读取资源。
    bool fresh = demo || !QFile::exists(path());
    QFile file(fresh ? ":/data/atlas.json" : path());
    if (!file.open(QIODevice::ReadOnly)) return file.errorString();
    auto obj = QJsonDocument::fromJson(file.readAll()).object();
    QString error = "数据文件格式有误，请检查 " + file.fileName();
    if (!obj["regions"].isArray() || !obj["roads"].isArray()) return error;
    for (QJsonValue v : obj["regions"].toArray()) {
        auto a = v.toArray();
        if (a.size() != 4 || a[0].toString().isEmpty() || a[1].toInt(-1) < 0) return error;
        const auto name = a[0].toString().toUtf8();
        graph.regions.push_back({name.constData(), a[1].toInt(), int(name.size())});
        positions.push_back(QPointF(a[2].toDouble(), a[3].toDouble()));
    }
    for (QJsonValue v : obj["roads"].toArray()) {
        auto a = v.toArray();
        if (a.size() != 4) return error;
        Road e{a[0].toInt(-1), a[1].toInt(-1), a[2].toInt(), a[3].toInt(-1)};
        if (e.a < 0 || e.a >= positions.size() || e.b < 0 || e.b >= positions.size() ||
            e.a == e.b || e.length <= 0 || e.risk < 0)
            return error;
        graph.roads.push_back(e);
    }
    // 边数组加载完毕后生成邻接表，再检查同一对顶点是否有重复边。
    graph.build();
    Array<int> seen(positions.size(), -1);
    for (int i = 0; i < graph.adj.size(); ++i)
        for (auto arc : graph.adj[i]) {
            if (seen[arc.to] == i) return error;
            seen[arc.to] = i;
        }
    for (QJsonValue v : obj["users"].toArray())
        users.push_back({v["id"].toString(), v["name"].toString(), v["gender"].toString(),
                         v["home"].toString(), v["salt"].toString(), v["hash"].toString(),
                         v["age"].toInt(20), v["admin"].toBool()});
    for (QJsonValue v : obj["logs"].toArray())
        logs.push_back({v["time"].toString(), v["account"].toString(), v["event"].toString()});
    if (fresh) {
        for (bool manager : {true, false}) {
            User u;
            u.id = manager ? "admin" : "zhou";
            u.name = manager ? "管理员" : "周宁";
            u.gender = "男";
            u.home = "长安";
            u.admin = manager;
            setPassword(u, manager ? "admin123" : "zhou123");
            users.push_back(u);
        }
        return save({});
    }
    if (users.empty() || !users[0].admin) return error;
    return {};
}

// 写入临时文件成功后整体替换，地域下标和道路端点始终同步。
QString Store::save(QString event) {
    if (!event.isEmpty())
        logs.insertAt(0, {QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss"), account, event});
    // 演示仍记录本次操作，但只修改内存，不写正式文件。
    if (demo) return {};
    QJsonArray regions, roads, accounts, history;
    for (int i = 0; i < positions.size(); ++i) {
        auto p = positions[i];
        regions.append(QJsonArray{name(i), graph.regions[i].supply, p.x(), p.y()});
    }
    for (auto e : graph.roads)
        roads.append(QJsonArray{e.a, e.b, e.length, e.risk});
    for (const auto &u : users)
        accounts.append(QJsonObject{{"id", u.id}, {"name", u.name}, {"admin", u.admin}, {"age", u.age}, {"gender", u.gender}, {"home", u.home}, {"salt", u.salt}, {"hash", u.hash}});
    for (const auto &l : logs)
        history.append(QJsonObject{{"time", l.time}, {"account", l.account}, {"event", l.event}});
    QJsonDocument doc(QJsonObject{{"regions", regions}, {"roads", roads}, {"users", accounts}, {"logs", history}});
    QDir().mkpath(QFileInfo(path()).absolutePath());
    // QSaveFile 先写临时文件，commit 成功后再替换旧文件。
    QSaveFile f(path());
    auto bytes = doc.toJson();
    if (!f.open(QIODevice::WriteOnly) || f.write(bytes) != bytes.size() || !f.commit()) {
        if (!event.isEmpty()) logs.removeAt(0);
        return f.errorString();
    }
    return {};
}

// 修改后立即保存；失败时撤销新增或恢复原记录，保持内存与旧存档一致。
QString Store::saveRegion(int row, Region region, QPointF location, const QString &event) {
    Region old{};
    if (row < 0)
        positions.push_back(location);
    else
        old = graph.regions[row];
    graph.setRegion(row, std::move(region));
    QString error = save(event);
    if (error.isEmpty()) return {};
    if (row < 0) {
        positions.pop_back();
        graph.removeRegion(positions.size());
    } else
        graph.setRegion(row, std::move(old));
    return error;
}

QString Store::removeRegion(int row, const QString &event) {
    // 删除地域会同时修改道路编号和坐标，保存失败时一起恢复。
    Graph old = graph;
    QPointF position = positions[row];
    graph.removeRegion(row);
    positions.removeAt(row);
    QString error = save(event);
    if (!error.isEmpty()) {
        graph = std::move(old);
        positions.insertAt(row, position);
    }
    return error;
}

// 边修改由 Graph 管理邻接关系，Store 仅负责保存及失败时恢复原边。
QString Store::saveRoad(int row, Road road, const QString &event) {
    Road old = row < 0 ? Road{} : graph.roads[row];
    graph.setRoad(row, road);
    QString error = save(event);
    if (!error.isEmpty()) {
        if (row < 0)
            graph.removeRoad(graph.roads.size() - 1);
        else
            graph.setRoad(row, old);
    }
    return error;
}

QString Store::removeRoad(int row, const QString &event) {
    Road old = graph.roads[row];
    graph.removeRoad(row);
    QString error = save(event);
    if (!error.isEmpty()) graph.insertRoad(row, old);
    return error;
}

// 移动坐标不改变图的连边与权值。
QString Store::moveRegion(int row, QPointF location) {
    std::swap(positions[row], location);
    QString error = save("移动地域 " + name(row));
    if (!error.isEmpty()) positions[row] = location;
    return error;
}

QString Store::saveUser(int row, User user, const QString &event) {
    if (row < 0)
        users.push_back(std::move(user));
    else
        std::swap(users[row], user);
    QString error = save(event);
    if (!error.isEmpty()) {
        if (row < 0)
            users.pop_back();
        else
            users[row] = std::move(user);
    }
    return error;
}

QString Store::removeUser(int row, const QString &event) {
    User old = users[row];
    users.removeAt(row);
    QString error = save(event);
    if (!error.isEmpty()) users.insertAt(row, old);
    return error;
}

// 日志编辑仅修改操作内容；保存时不再生成一条操作日志。
QString Store::editLog(int row, QString text) {
    logs[row].event.swap(text);
    QString error = save({});
    if (!error.isEmpty()) logs[row].event = text;
    return error;
}

QString Store::removeLog(int row) {
    LogEntry old = logs[row];
    logs.removeAt(row);
    QString error = save({});
    if (!error.isEmpty()) logs.insertAt(row, old);
    return error;
}
