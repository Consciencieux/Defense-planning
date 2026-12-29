#include "Login.h"
#include "Workspace.h"

LoginDialog::LoginDialog(Store &store, Store &demo, QWidget *parent) : QDialog(parent), db(store), sample(demo) {
    setObjectName("loginWindow");
    setWindowTitle("大周防务建设规划系统");
    auto *form = new QVBoxLayout(this);
    form->setSizeConstraint(QLayout::SetFixedSize);
    form->setContentsMargins(32, 28, 32, 30);
    form->setSpacing(8);
    auto *header = new QHBoxLayout;
    header->addWidget(Ui::label("登录", "pageTitle"));
    header->addStretch();
    header->addWidget(Ui::themeButton());
    form->addLayout(header);
    form->addSpacing(10);
    auto field = [&](const QString &text) {
        auto *label = Ui::label(text, "fieldLabel");
        auto *input = new QLineEdit;
        input->setFixedSize(296, 32);
        label->setBuddy(input);
        input->setAccessibleName(text);
        form->addWidget(label);
        form->addWidget(input);
        form->addSpacing(4);
        return input;
    };
    id = field("账号");
    password = field("密码");
    password->setEchoMode(QLineEdit::Password);
    reveal = new QCheckBox("显示密码");
    form->addWidget(reveal, 0, Qt::AlignLeft);
    connect(reveal, &QCheckBox::toggled, this,
            [this](bool on) { password->setEchoMode(on ? QLineEdit::Normal : QLineEdit::Password); });
    error = Ui::label("", "error");
    error->setWordWrap(true);
    error->hide();
    form->addWidget(error);
    form->addSpacing(6);
    for (auto *input : {id, password})
        connect(input, &QLineEdit::textChanged, error, &QLabel::hide);

    auto *submit = Ui::button("登录", "primary");
    submit->setFixedHeight(34);
    submit->setDefault(true);
    form->addWidget(submit);
    // 账号密码输入只校验正式数据；演示按钮独立进入指定演示角色。
    connect(submit, &QPushButton::clicked, this, [this] { enter(db); });
    form->addSpacing(12);
    form->addWidget(Ui::hairline());
    form->addSpacing(6);
    auto *roles = new QHBoxLayout;
    roles->setSpacing(8);
    for (bool admin : {false, true}) {
        auto *role = Ui::button(admin ? "管理员演示" : "研究员演示");
        role->setFixedHeight(32);
        roles->addWidget(role);
        connect(role, &QPushButton::clicked, this, [this, admin] {
            sample.account = admin ? "演示管理员" : "演示研究员";
            sample.admin = admin;
            sample.save("登录");
            active = &sample;
            accept();
        });
    }
    form->addLayout(roles);
    id->setFocus();
}

void LoginDialog::enter(Store &store) {
    QString reason;
    if (!store.login(id->text().trimmed(), password->text()))
        reason = "账号或密码有误，请重新输入。";
    else
        reason = store.save("登录");
    if (!reason.isEmpty()) {
        error->setText(reason);
        error->show();
        password->selectAll();
        password->setFocus();
        return;
    }
    active = &store;
    accept();
}

// 退出角色工作区时清空输入与错误提示，不重建 Store。
void LoginDialog::reset() {
    active = nullptr;
    reveal->setChecked(false);
    password->clear();
    id->clear();
    error->hide();
    id->setFocus();
}
