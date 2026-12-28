#pragma once
#include "storage/Store.h"
#include <QtWidgets>

class Window : public QDialog {
    void keyPressEvent(QKeyEvent *) override;

  public:
    explicit Window(Store &, QWidget *parent = nullptr);
};
