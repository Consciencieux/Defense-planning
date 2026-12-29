#pragma once
#include "algorithms/Plan.h"
#include "map/Atlas.h"
#include "PlanningPanel.h"
#include "PlanningMap.h"
#include <QtWidgets>
#include <thread>

class PlanningPage : public QWidget {
    Q_OBJECT
    Store &db;
    PlanningMap *map;
    Atlas *atlas;
    PlanningPanel *panel;
    Array<bool> candidates;
    Result answers[5];
    QTimer timer;
    bool busy = false;
    Mode routeMode = Distance, previousRoute = Distance;
    int moving = -1;
    struct Move {
        int node;
        QPointF before, after;
    };
    Array<Move> moves;
    int cursor = 0;
    std::jthread worker;

    PlanningTask task() const { return panel->task(); }
    Mode currentMode() const {
        return task() == PlanningTask::Roads ? Network : task() == PlanningTask::Sites ? Site : routeMode;
    }
    bool connecting() const { return atlas->source >= 0 || atlas->placing; }
    void selectRegion(int index);
    void locateSearchResult(int index, bool road);
    void bindEditing();
    void finishRoad(int index);
    bool editRegion(int row, QPointF location = {});
    bool editRoad(int row, int first = -1, int second = -1);
    bool removeMapRecord(int node, int road);
    bool moveRegion(int node, QPointF target);
    void placeAt(QPointF);
    void beginPlace(int);
    void connectFrom(int);
    void clearRoutes();
    void compareSite(int);
    void cancelConnection();
    void routeInputsChanged();
    void refresh(bool record);
    void showResult(QString error, bool record);
    void selectRoute(Mode);
    void startSupply(bool record);
    QString siteNames(const Array<int> &) const;
    void render(int);
    void step();
    void pause();
    void logResult();
    void setMapHint(const QString &);
    void mapMenu(int, int, QPointF, QPoint);
    void resetMap(int removed = -1);
    void resizeEvent(QResizeEvent *) override;

public:
    void cancelAction();
    explicit PlanningPage(Store &, QWidget *parent = nullptr);
};
