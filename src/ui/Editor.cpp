#include "Editor.h"

bool saved(QWidget *parent, const QString &error) {
    if (error.isEmpty()) return true;
    QMessageBox::warning(parent, "保存失败", error);
    return false;
}

// 默认动作是取消，只有明确点击删除才返回成功。
bool confirmDelete(QWidget *parent, const QString &message) {
    QMessageBox box(QMessageBox::Warning, "确认删除", message, QMessageBox::NoButton, parent);
    auto *remove = box.addButton("删除", QMessageBox::AcceptRole);
    remove->setObjectName("danger");
    auto *cancel = box.addButton("取消", QMessageBox::RejectRole);
    box.setDefaultButton(cancel);
    box.exec();
    return box.clickedButton() == remove;
}

Editor::Editor(QWidget *parent, const QString &title, const QString &subtitle) : QDialog(parent) {
    setObjectName("editorDialog");
    setWindowTitle(title);
    setMinimumWidth(460);
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(28, 24, 28, 22);
    outer->setSpacing(12);
    form->setRowWrapPolicy(QFormLayout::DontWrapRows);
    form->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    form->setHorizontalSpacing(22);
    form->setVerticalSpacing(11);
    if (!subtitle.isEmpty()) {
        auto *context = Ui::label(subtitle, "muted");
        context->setTextInteractionFlags(Qt::TextSelectableByMouse);
        outer->addWidget(context);
    }
    outer->addLayout(form);

    error->setParent(this);
    error->setWordWrap(true);
    error->hide();
    outer->addSpacing(2);
    outer->addWidget(Ui::hairline());
    outer->addSpacing(2);
    auto *actions = new QHBoxLayout;
    actions->addStretch();
    auto *cancel = Ui::button("取消");
    cancel->setFixedSize(76, 32);
    save->setFixedSize(76, 32);
    save->setDefault(true);
    actions->addWidget(cancel);
    actions->addWidget(save);
    outer->addLayout(actions);
    QObject::connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
}

// 将同一个错误提示移动到出错字段下方，避免多处重复提示。
void Editor::fail(QWidget *invalid, const QString &reason) {
    disconnect(clearError);
    if (form->indexOf(error) >= 0) delete form->takeRow(error).fieldItem;
    int index;
    QFormLayout::ItemRole role;
    form->getWidgetPosition(invalid, &index, &role);
    form->insertRow(index + 1, error);
    error->setText(reason);
    error->show();
    invalid->setFocus();
    if (auto *edit = qobject_cast<QLineEdit *>(invalid))
        clearError = QObject::connect(edit, &QLineEdit::textChanged, error, &QWidget::hide);
    else if (auto *text = qobject_cast<QPlainTextEdit *>(invalid))
        clearError = QObject::connect(text, &QPlainTextEdit::textChanged, error, &QWidget::hide);
    else
        clearError = QObject::connect(qobject_cast<QComboBox *>(invalid), &QComboBox::currentIndexChanged,
                                      error, &QWidget::hide);
}

QLineEdit *Editor::field(const QString &label, const QString &value) {
    auto *input = new QLineEdit(value);
    input->setMaxLength(64);
    input->setAccessibleName(label);
    form->addRow(Ui::label(label, "fieldLabel"), input);
    return input;
}

QSpinBox *Editor::number(const QString &label, int value, int low, int high) {
    auto *input = new QSpinBox;
    input->setRange(low, high);
    input->setValue(value);
    input->setAccessibleName(label);
    form->addRow(Ui::label(label, "fieldLabel"), input);
    return input;
}

QComboBox *Editor::combo(const QString &label, const Array<QString> &list, int index) {
    auto *input = new QComboBox;
    for (const auto &text : list) input->addItem(text);
    input->setCurrentIndex(index);
    input->setAccessibleName(label);
    form->addRow(Ui::label(label, "fieldLabel"), input);
    return input;
}
