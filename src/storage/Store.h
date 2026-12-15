#pragma once
#include "core/Graph.h"
#include <QJsonObject>
#include <QList>
#include <QPointF>

struct Store {
    Graph graph;
    QList<QPointF> positions;
    bool demo = false;
    QList<QJsonObject> users, logs;
    QString account;
    bool admin = false;
    QString name(int i) const { return QString::fromStdString(graph.regions.at(i).name); }
    QString load();
    QString save(QString event);
    bool login(QString id, QString password);
    static void setPassword(QJsonObject &, QString);
};
