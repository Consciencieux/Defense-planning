#pragma once
#include "storage/Store.h"
#include <QtWidgets>

class ManagementPage;

class Window : public QDialog {

    Array<ManagementPage *> managementPages;
    void keyPressEvent(QKeyEvent *) override;

  public:
    explicit Window(Store &, QWidget *parent = nullptr);
};
