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
    QWidget *inputs, *endpoints, *routes, *candidates, *player, *tools, *zoomBar, *hintCard;
    QComboBox *from, *to, *display;
    QListWidget *choices;
    QTreeWidget *detail;
    QLabel *mapHint, *title, *summary, *method, *message;
    QPushButton *play, *next, *cancelRoad, *emptyAction, *zoomOut, *zoomIn, *toggle;
    QSlider *scrubber;
    std::array<QPushButton *, 3> option;
    std::array<QLabel *, 3> value, info, supply, swatch;
    std::array<Result, 5> answers;
    Mode mode = Distance;
    QTimer timer;
    int generation = 0;
    bool pickStart = true, busy = false;
    std::jthread worker;

    int task() const { return taskGroup->checkedId(); }
    void buildMap();
    void buildSide(QVBoxLayout *);
    void refresh(bool record);
    void selectRoute(Mode);
    void render(int);
    void step();
    void pause();
    void logResult();
    void setMapHint(const QString &);
    void mapMenu(int, int, QPointF, QPoint);
    void resetMap(int removed = -1);
    void resizeEvent(QResizeEvent *) override;
    bool eventFilter(QObject *, QEvent *) override;

  public:
    bool connecting() const { return atlas->source >= 0; }
    void cancelConnection();
    PlanningPage(Store &, QButtonGroup *, QVBoxLayout *, QWidget *);
};
