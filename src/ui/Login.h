#pragma once
#include "storage/Store.h"
#include <QtWidgets>

// 登录页持有两套数据环境的引用，active 记录本次登录选择。
class LoginDialog : public QDialog {
    Store &db, &sample;
    Store *active = nullptr;
    QLineEdit *id, *password;
    QLabel *error;

    void enter(Store &);
    QCheckBox *reveal;

public:
    LoginDialog(Store &store, Store &demo, QWidget *parent = nullptr);
    Store *activeStore() const { return active; }
    void reset();
};
