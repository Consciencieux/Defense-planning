#pragma once
#include "map/Atlas.h"
#include <QtWidgets>
#include <thread>

class PlanningPage : public QWidget {
    Q_OBJECT
    Store &db;
    Atlas *atlas;
    QButtonGroup *taskGroup, *metricGroup;
    QStackedWidget *inputStack;
    QComboBox *from, *to;
    QListWidget *choices;
    QLabel *candidateCount, *mapHint, *mapLegend, *siteCriterion;
    QComboBox *display;
    QLabel *emptyHint;
    QLabel *resultName, *resultValue, *resultHint, *method, *detail;
    QScrollArea *resultScroll;
    QPushButton *solve, *advancedToggle, *play, *next, *cancelRoad, *emptyAction, *zoomOut, *zoomIn;
    QWidget *advancedArea, *bottomFill;
    QVBoxLayout *sideLayout = nullptr;
    QTimer timer;
    Result result;
    int frame = -1;
    int generation = 0;
    bool pickStart = true;
    std::jthread worker;

    Mode mode() const;
    int task() const { return taskGroup->checkedId(); }
    void setTask(int);
    void updateSelection();
    void clearResult();
    void updateInputSizing();
    void updateEmptyState();
    void showError(const QString &);
    void compute();
    void render(int);
    void step();
    void mapMenu(int, int, QPointF, QPoint);
    void resetMap(int removed = -1);
    void logResult();

  public:
    bool connecting() const { return atlas->source >= 0; }
    void cancelConnection();
    PlanningPage(Store &, QHBoxLayout *, QWidget *parent = nullptr);
    ~PlanningPage();
};
