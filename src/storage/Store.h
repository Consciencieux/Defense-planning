#pragma once
#include "core/Graph.h"
#include <QPointF>
#include <QString>

struct User {
    QString id, name, gender, home, salt, hash;
    int age = 20;
    bool admin = false;
};
struct LogEntry {
    QString time, account, event;
};

struct Store {
    Graph graph;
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
