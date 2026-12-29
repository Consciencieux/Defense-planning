#pragma once
#include "storage/Store.h"
#include <QtWidgets>

// 工作区依据已登录的角色创建管理页面或研究员页面。
class Window : public QDialog {
    void keyPressEvent(QKeyEvent *) override;

public:
    explicit Window(Store &, QWidget *parent = nullptr);
};
