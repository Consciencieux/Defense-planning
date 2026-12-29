#pragma once
#include "system/Records.h"
#include <QtWidgets>

// 登录页持有两套数据环境的引用，active 记录本次登录选择。
class LoginDialog : public QDialog {
    Records &db, &sample;
    Records *active = nullptr;
    QLineEdit *id, *password;
    QLabel *error;

    void enter(Records &); // 校验当前输入，登录成功后记录所用数据环境。
    QCheckBox *reveal;

public:
    LoginDialog(Records &store, Records &demo, QWidget *parent = nullptr);
    Records *activeStore() const { return active; }
    void reset(); // 清空登录输入及上次会话环境引用。
};
