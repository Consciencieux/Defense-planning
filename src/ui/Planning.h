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
    QLabel *candidateCount, *mapHint, *mapLegend, *edgeMetric, *siteCriterion;
    QLabel *emptyHint;
    QLabel *resultName, *resultValue, *resultHint, *method, *detail;
    QScrollArea *resultScroll;
    QPushButton *solve, *advancedToggle, *play, *next, *layoutButton, *cancelLayoutButton, *emptyAction;
    QWidget *advancedArea, *bottomFill;
    QVBoxLayout *sideLayout = nullptr;
    QTimer timer;
    Result result;
    int frame = -1;
    int generation = 0;
    bool pickStart = true;
    bool layoutDirty = false;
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
    bool finishLayout(bool);
    void logResult();

  signals:
    void editRegionRequested(int);
    void manageRegionsRequested();

  public:
    explicit PlanningPage(Store &, QWidget *parent = nullptr);
    ~PlanningPage();
    void resetMap();
    bool leave();
    void cancelLayout();
};
