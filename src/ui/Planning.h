#pragma once
#include "map/Atlas.h"
#include <QtWidgets>
#include <thread>
#include <array>

class PlanningPage : public QWidget {
    Q_OBJECT
    Store &db;
    Atlas *atlas;
    QVBoxLayout *railLayout;
    QButtonGroup *taskGroup;
    QWidget *inputs, *endpoints, *routes, *metrics, *player, *tools, *zoomBar, *hintCard;
    QComboBox *from, *to;
    QSet<int> candidates;
    QPushButton *cancelSearch, *backToBest;
    QLabel *mapHint, *title, *summary, *method, *message;
    QPushButton *play, *next, *cancelRoad, *emptyAction, *zoomOut, *zoomIn, *toggle;
    QSlider *scrubber;
    std::array<QPushButton *, 3> option;
    std::array<QLabel *, 3> value;
    void showComponents();
    std::array<Result, 5> answers;
    Mode mode = Distance;
    QTimer timer;
    int generation = 0;
    bool busy = false;
    Mode routeMode = Distance, previousRoute = Distance;
    int lastTask = -1, moving = -1;
    QLineEdit *mapSearch;
    QStandardItemModel *searchModel;
    QUndoStack moves;
    void refreshSearch();
    void placeAt(QPointF);
    void beginPlace(int);
    void connectFrom(int);
    void clearRoutes();
    void compareSite(int);
    std::jthread worker;

    int task() const { return taskGroup->checkedId(); }
    void buildMap();
    void buildSide(QVBoxLayout *);
    void refresh(bool record);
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
    bool connecting() const { return atlas->source >= 0 || atlas->placing; }
    void cancelConnection();
    PlanningPage(Store &, QButtonGroup *, QVBoxLayout *, QWidget *);
};
