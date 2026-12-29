#include "Records.h"
#include <QtCore>

static QString path() {
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/dazhou.json";
}

// 由文件内容重建顺序表和链式邻接表，普通读取和失败恢复共用此入口。
bool Records::read(const QByteArray &bytes, bool fresh) {
    const auto obj = QJsonDocument::fromJson(bytes).object();
    if (!obj["regions"].isArray() || !obj["roads"].isArray()) return false;
    graphData.clear();
    userData.clear();
    logData.clear();
    for (QJsonValue v : obj["regions"].toArray()) {
        const auto a = v.toArray();
        if (a.size() != 4 || !a[2].isDouble() || !a[3].isDouble()) return false;
        Region region{a[0].toString().toStdString(), a[1].toInt(-1), a[2].toDouble(), a[3].toDouble()};
        if (!regionError(region).isEmpty()) return false;
        graphData.insertVertex(region);
    }
    for (QJsonValue v : obj["roads"].toArray()) {
        const auto a = v.toArray();
        if (a.size() != 4) return false;
        Road r{a[0].toInt(-1), a[1].toInt(-1), a[2].toInt(), a[3].toInt(-1)};
        if (!graphData.insertEdge(r)) return false;
    }
    // 首次运行或进入独立演示环境时，根据内嵌图数据建立初始账号。
    if (fresh) {
        for (bool manager : {true, false}) {
            User u;
            u.id = manager ? "admin" : "zhou";
            u.name = manager ? "管理员" : "周宁";
            u.gender = "男";
            u.home = "长安";
            u.admin = manager;
            setPassword(u, manager ? "admin123" : "zhou123");
            userData.append(u);
        }
        return true;
    }
    // 存档读取保留同样的账号有效性约束，再按原顺序装入记录。
    if (!obj["users"].isArray() || !obj["logs"].isArray()) return false;
    for (QJsonValue v : obj["users"].toArray()) {
        if (!v.isObject() || !v["admin"].isBool()) return false;
        User user{v["id"].toString(), v["name"].toString(), v["gender"].toString(),
                  v["home"].toString(), v["salt"].toString(), v["hash"].toString(),
                  v["age"].toInt(-1), v["admin"].toBool()};
        if (!userError(user).isEmpty() || user.salt.isEmpty() || user.hash.isEmpty()) return false;
        userData.append(user);
    }
    for (QJsonValue v : obj["logs"].toArray())
        logData.append({v["time"].toString(), v["account"].toString(), v["event"].toString()});
    return !userData.empty() && userData[0].admin;
}

QString Records::load() {
    bool fresh = demo || !QFile::exists(path());
    QFile file(fresh ? ":/data/atlas.json" : path());
    if (!file.open(QIODevice::ReadOnly)) return file.errorString();
    const auto bytes = file.readAll();
    if (!read(bytes, fresh)) return "数据文件格式有误，请检查 " + file.fileName();
    if (fresh) return save();
    savedFile = bytes;
    return {};
}

// 新日志与本次数据修改一起保存；演示场景在追加日志后即返回。
QString Records::save(const QString &event) {
    if (!event.isEmpty())
        logData.insert(0, {QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss"), account, event});
    if (demo) return {};

    QJsonArray cities, edges, accounts, history;
    for (int i = 0; i < graphData.vertexCount(); ++i) {
        const Region &r = graphData.region(i);
        cities.append(QJsonArray{name(i), r.supply, r.x, r.y});
    }
    const auto roads = roadsInOrder();
    for (int i = 0; i < roads.size(); ++i) {
        const Road &r = roads[i];
        edges.append(QJsonArray{r.a, r.b, r.length, r.risk});
    }
    for (int i = 0; i < userData.size(); ++i) {
        const User &u = userData[i];
        accounts.append(QJsonObject{{"id", u.id}, {"name", u.name}, {"admin", u.admin}, {"age", u.age}, {"gender", u.gender}, {"home", u.home}, {"salt", u.salt}, {"hash", u.hash}});
    }
    for (int i = 0; i < logData.size(); ++i) {
        const LogEntry &l = logData[i];
        history.append(QJsonObject{{"time", l.time}, {"account", l.account}, {"event", l.event}});
    }
    QJsonDocument doc(QJsonObject{{"regions", cities}, {"roads", edges}, {"users", accounts}, {"logs", history}});
    const auto bytes = doc.toJson();
    QDir().mkpath(QFileInfo(path()).absolutePath());
    QSaveFile file(path());
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()) {
        // 用最近一次成功读写的文件内容恢复全部记录，包括本次操作的日志。
        if (!savedFile.isEmpty()) read(savedFile, false);
        return file.errorString();
    }
    savedFile = bytes;
    return {};
}
