#pragma once
#include "storage/Store.h"
#include <QtWidgets>

class LoginDialog : public QDialog {
    Store &db, &sample;
    Store *active = nullptr;
    QLineEdit *id, *password;
    QLabel *error;

    void enter(Store &);
    QCheckBox *reveal;
    QPushButton *submit;
    void showDefaults();

  public:
    LoginDialog(Store &store, Store &demo, QWidget *parent = nullptr);
    Store *activeStore() const { return active; }
    void reset();
};
