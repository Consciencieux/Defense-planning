#include "Store.h"
#include <QPasswordDigestor>
#include <QtCore>

static QString path() {
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/dazhou.json";
}
static QString digest(QString password, QString salt) {
    return QString::fromLatin1(QPasswordDigestor::deriveKeyPbkdf2(QCryptographicHash::Sha256, password.toUtf8(),
                                                                  salt.toUtf8(), 120000, 32)
                                   .toHex());
}
void Store::setPassword(QJsonObject &u, QString password) {
    auto salt = QUuid::createUuid().toString();
    u["salt"] = salt;
    u["hash"] = digest(password, salt);
}
bool Store::login(QString id, QString password) {
    for (auto &u : users)
        if (u["id"] == id && digest(password, u["salt"].toString()) == u["hash"].toString()) {
            account = id;
            admin = u["admin"].toBool();
            return true;
        }
    return false;
}
QString Store::load() {
    bool fresh = demo || !QFile::exists(path());
    QFile file(fresh ? ":/data/atlas.json" : path());
    if (!file.open(QIODevice::ReadOnly)) return file.errorString();
    auto obj = QJsonDocument::fromJson(file.readAll()).object();
    QString error = "数据文件格式有误，请检查 " + file.fileName();
    if (!obj["regions"].isArray() || !obj["roads"].isArray()) return error;
    for (auto v : obj["regions"].toArray()) {
        auto a = v.toArray();
        if (a.size() != 4 || a[0].toString().isEmpty() || a[1].toInt(-1) < 0) return error;
        graph.regions.push_back({a[0].toString().toStdString(), a[1].toInt()});
        positions.append(QPointF(a[2].toDouble(), a[3].toDouble()));
    }
    QSet<QPair<int, int>> pairs;
    for (auto v : obj["roads"].toArray()) {
        auto a = v.toArray();
        if (a.size() != 4) return error;
        Road e{a[0].toInt(-1), a[1].toInt(-1), a[2].toInt(), a[3].toInt(-1)};
        const auto key = e.endpoints();
        if (key.first < 0 || key.second >= positions.size() || e.a == e.b || pairs.contains(key) ||
            e.length <= 0 || e.risk < 0)
            return error;
        pairs.insert(key);
        graph.roads.push_back(e);
    }
    graph.build();
    for (auto v : obj["users"].toArray())
        users.append(v.toObject());
    for (auto v : obj["logs"].toArray())
        logs.append(v.toObject());
    if (fresh) {
        for (bool manager : {true, false}) {
            QJsonObject u{{"id", manager ? "admin" : "zhou"},
                          {"admin", manager},
                          {"name", manager ? "管理员" : "周宁"},
                          {"gender", "男"},
                          {"age", 20},
                          {"home", "长安"}};
            setPassword(u, manager ? "admin123" : "zhou123");
            users.append(u);
        }
        return save({});
    }
    if (users.isEmpty() || !users.first()["admin"].toBool()) return error;
    return {};
}

// 写入临时文件成功后整体替换，地域下标和道路端点始终同步。
QString Store::save(QString event) {
    if (!event.isEmpty())
        logs.prepend(QJsonObject{{"time", QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss")},
                                 {"account", account},
                                 {"event", event}});
    if (demo) return {};
    QJsonArray regions, roads, accounts, history;
    for (int i = 0; i < positions.size(); ++i) {
        auto p = positions[i];
        regions.append(QJsonArray{name(i), graph.regions[i].supply, p.x(), p.y()});
    }
    for (auto e : graph.roads)
        roads.append(QJsonArray{e.a, e.b, e.length, e.risk});
    for (auto u : users)
        accounts.append(u);
    for (auto l : logs)
        history.append(l);
    QJsonDocument doc(QJsonObject{{"regions", regions}, {"roads", roads}, {"users", accounts}, {"logs", history}});
    QDir().mkpath(QFileInfo(path()).absolutePath());
    QSaveFile f(path());
    auto bytes = doc.toJson();
    if (!f.open(QIODevice::WriteOnly) || f.write(bytes) != bytes.size() || !f.commit()) return f.errorString();
    return {};
}

QString Store::commit(Store data, const QString &event) {
    const auto error = data.save(event);
    if (error.isEmpty()) *this = std::move(data);
    return error;
}
