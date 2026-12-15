#pragma once
#include "storage/Store.h"
#include <QtWidgets>

class PlanningPage;
class ManagementPage;

class Window : public QDialog {
    Store &db;
    QStackedWidget *stack;
    QButtonGroup *navigation;
    PlanningPage *planning = nullptr;
    QList<ManagementPage *> managementPages;
    void refreshData();
    void done(int) override;

  public:
    explicit Window(Store &, QWidget *parent = nullptr);
};
