#include "Login.h"
#include "Controls.h"

LoginDialog::LoginDialog(Store &store, Store &demo, QWidget *parent) : QDialog(parent), db(store), sample(demo) {
    setWindowTitle("大周防务建设规划系统");
    setFixedWidth(418);
    auto form = new QVBoxLayout(this);
    form->setContentsMargins(32, 28, 32, 28);
    form->setSpacing(12);
    form->addWidget(Ui::label("账号登录", "pageTitle"));
    auto field = [&](QString text) {
        auto label = Ui::label(text);
        auto input = new QLineEdit;
        label->setBuddy(input);
        input->setAccessibleName(text);
        form->addWidget(label);
        form->addWidget(input);
        return input;
    };
    id = field("账号");
    password = field("密码");
    password->setEchoMode(QLineEdit::Password);
    reveal = new QCheckBox("显示密码");
    form->addWidget(reveal);
    connect(reveal, &QCheckBox::toggled, this,
            [this](bool on) { password->setEchoMode(on ? QLineEdit::Normal : QLineEdit::Password); });
    error = Ui::label("", "error");
    error->setWordWrap(true);
    error->hide();
    form->addWidget(error);
    for (auto input : {id, password})
        connect(input, &QLineEdit::textChanged, error, &QLabel::hide);
    submit = Ui::button("登录", "primary");
    submit->setDefault(true);
    form->addWidget(submit);
    connect(submit, &QPushButton::clicked, this, [this] { enter(db); });
    form->addSpacing(14);
    form->addWidget(Ui::label("课程演示使用独立数据，退出程序后重置。", "muted"));
    auto roles = new QHBoxLayout;
    for (bool admin : {false, true}) {
        auto role = Ui::button(admin ? "管理员演示" : "研究员演示");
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

void LoginDialog::reset() {
    active = nullptr;
    reveal->setChecked(false);
    password->clear();
    id->clear();
    error->hide();
    id->setFocus();
}
