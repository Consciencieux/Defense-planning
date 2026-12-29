#pragma once
#include <QtWidgets>

// 基础控件按 objectName 接入统一样式，具体功能由调用方连接信号。
namespace Ui {
inline QPushButton *button(const QString &text, const QString &objectName = {}) {
    auto *b = new QPushButton(text);
    b->setObjectName(objectName);
    b->setAutoDefault(false);
    b->setCursor(Qt::PointingHandCursor);
    return b;
}

inline QLabel *label(const QString &text = {}, const QString &objectName = {}) {
    auto *l = new QLabel(text);
    l->setObjectName(objectName);
    return l;
}

inline QFrame *hairline() {
    auto *line = new QFrame;
    line->setObjectName("hairline");
    line->setFixedHeight(1);
    return line;
}

inline void focusSearch(QWidget *scope, QLineEdit *field) { // 绑定查找快捷键，聚焦并选中搜索文字。
    auto *shortcut = new QShortcut(QKeySequence::Find, scope);
    QObject::connect(shortcut, &QShortcut::activated, field, [field] {
        field->setFocus();
        field->selectAll();
    });
}
} // namespace Ui
