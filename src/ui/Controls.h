#pragma once
#include <QtWidgets>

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

inline void focusSearch(QWidget *scope, QLineEdit *field) {
    auto *shortcut = new QShortcut(QKeySequence::Find, scope);
    QObject::connect(shortcut, &QShortcut::activated, field, [field] {
        field->setFocus();
        field->selectAll();
    });
}
} // namespace Ui
