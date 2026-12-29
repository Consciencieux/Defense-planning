#pragma once
#include "algorithms/Plan.h"
#include "map/Atlas.h"
#include <QtWidgets>
#include <thread>

class PlanningPage : public QWidget {
    Q_OBJECT
    Store &db;
    Atlas *atlas;
    QVBoxLayout *railLayout;
    QButtonGroup *taskGroup;
    QWidget *inputs, *metrics, *player, *tools, *zoomBar, *hintCard;
    QComboBox *from, *to;
    Array<bool> candidates;
    QPushButton *cancelSearch, *backToBest;
    QLabel *mapHint, *title, *summary, *method, *message;
    QPushButton *play, *emptyAction, *toggle;
    QSlider *scrubber;
    QPushButton *option[3]{};
    QLabel *value[3]{};
    Result answers[5];
    QTimer timer;
    bool busy = false;
    Mode routeMode = Distance, previousRoute = Distance;
    int moving = -1;
    QLineEdit *mapSearch;
    QStandardItemModel *searchModel;
    struct Move {
        int node;
        QPointF before, after;
    };
    Array<Move> moves;
    int cursor = 0;
    std::jthread worker;

    void selectRegion(int index);
    void bindEditing();
    void finishRoad(int index);
    bool editRegion(int row, QPointF location = {});
    bool editRoad(int row, int first = -1, int second = -1);
    bool removeMapRecord(int node, int road);
    bool moveRegion(int node, QPointF target);
    void refreshSearch();
    void placeAt(QPointF);
    void beginPlace(int);
    void connectFrom(int);
    void clearRoutes();
    void compareSite(int);

    int task() const { return taskGroup->checkedId(); }
    Mode currentMode() const { return task() == 1 ? Network : task() == 2 ? Site
                                                                          : routeMode; }
    bool connecting() const { return atlas->source >= 0 || atlas->placing; }
    void cancelConnection();
    void routeInputsChanged();
    void buildMap();
    void buildSearch(QBoxLayout *);
    void buildZoom(QBoxLayout *);
    void buildSide(QVBoxLayout *);
    void buildRouteInputs(QVBoxLayout *);
    void buildPlayback(QVBoxLayout *);
    void refresh(bool record);
    void showResult(QString error, bool record);
    void selectRoute(Mode);
    void startSupply();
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
    PlanningPage(Store &, QButtonGroup *, QVBoxLayout *, QWidget *);
};
