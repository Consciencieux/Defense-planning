#pragma once
#include "Controls.h"
#include "core/Array.h"

bool saved(QWidget *parent, const QString &error);
bool confirmDelete(QWidget *parent, const QString &message);

// 共用表单、输入校验反馈和保存入口，由调用方负责业务字段与写入。
class Editor : public QDialog {
    QLabel *error = Ui::label("", "error");
    QMetaObject::Connection clearError;

public:
    Editor(QWidget *parent, const QString &title, const QString &subtitle = {});
    QFormLayout *form = new QFormLayout;
    QPushButton *save = Ui::button("保存", "primary");
    QLineEdit *field(const QString &label, const QString &value);
    QSpinBox *number(const QString &label, int value, int low, int high = 999999);
    QComboBox *combo(const QString &label, const Array<QString> &list, int index);
    void fail(QWidget *invalid, const QString &reason);
    QString description(const QString &item) const { return windowTitle() + " " + item; }
};
