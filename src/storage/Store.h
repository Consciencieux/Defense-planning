#pragma once
#include "core/Graph.h"
#include <QString>
#include <QPointF>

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
    QString name(int i) const { return QString::fromStdString(graph.regions[i].name); }
    QString roadName(const Road &road) const { return name(road.a) + " 至 " + name(road.b); }
    QString load();
    QString save(QString event);
    QString commit(Store data, const QString &event);
    bool login(QString id, QString password);
    static void setPassword(User &, QString);
};
