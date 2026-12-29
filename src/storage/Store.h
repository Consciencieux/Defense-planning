#pragma once
#include "core/Graph.h"
#include <QPointF>
#include <QString>

// 账户存储随机盐及派生哈希，不保存密码原文。
struct User {
    QString id, name, gender, home, salt, hash;
    int age = 20;
    bool admin = false;
};
// 日志记录操作当时的账号名称，不引用可能被删除或改名的账号下标。
struct LogEntry {
    QString time, account, event;
};

// 一个 Store 表示一份数据环境；正式与演示各拥有独立实例。
struct Store {
    Graph graph;
    // 坐标与图的顶点数组按下标一一对应，仅用于显示和地图交互。
    Array<QPointF> positions;
    bool demo = false;
    Array<User> users;
    Array<LogEntry> logs;
    QString account;
    bool admin = false;
    QString name(int i) const {
        const auto &text = graph.regions[i].name;
        return QString::fromUtf8(text.begin(), text.size());
    }
    QString roadName(const Road &road) const { return name(road.a) + " 至 " + name(road.b); }
    QString load();
    QString save(QString event);
    QString saveRegion(int row, Region region, QPointF location, const QString &event);
    QString removeRegion(int row, const QString &event);

    QString saveRoad(int row, Road road, const QString &event);
    QString removeRoad(int row, const QString &event);
    QString moveRegion(int row, QPointF location);
    QString saveUser(int row, User user, const QString &event);
    QString removeUser(int row, const QString &event);
    QString editLog(int row, QString text);
    QString removeLog(int row);

    bool login(QString id, QString password);
    static void setPassword(User &, QString);
};
