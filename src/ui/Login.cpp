#include "Login.h"
#include "Controls.h"

LoginDialog::LoginDialog(Store &store, Store &demo, QWidget *parent) : QDialog(parent), db(store), sample(demo) {
    setWindowTitle("大周防务建设规划系统");
    setFixedWidth(418);
    auto form = new QVBoxLayout(this);
    form->setContentsMargins(32, 28, 32, 28);
    form->setSpacing(12);
    auto title = new QHBoxLayout;
    title->addWidget(Ui::label("账号登录", "pageTitle"));
    title->addStretch();
    auto defaults = Ui::button("查看初始账号", "textButton");
    title->addWidget(defaults);
    form->addLayout(title);
    connect(defaults, &QPushButton::clicked, this, &LoginDialog::showDefaults);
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
    form->addWidget(Ui::label("演示数据在退出程序后重置。", "muted"));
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

void LoginDialog::showDefaults() {
    QDialog picker(this);
    picker.setWindowTitle("初始账号");
    auto *layout = new QVBoxLayout(&picker);
    layout->setContentsMargins(24, 22, 24, 22);
    auto *grid = new QGridLayout;
    grid->setHorizontalSpacing(18);
    grid->setVerticalSpacing(12);
    const QStringList labels{"身份", "账号", "初始密码"};
    for (int column = 0; column < 3; ++column)
        grid->addWidget(Ui::label(labels[column], "fieldLabel"), 0, column);
    for (int manager = 0; manager < 2; ++manager) {
        int row = manager + 1;
        QString user = manager ? "admin" : "zhou", pass = manager ? "admin123" : "zhou123";
        grid->addWidget(new QLabel(manager ? "管理员" : "研究员"), row, 0);
        grid->addWidget(new QLabel(user), row, 1);
        grid->addWidget(new QLabel(pass), row, 2);
        auto *fill = Ui::button("填入");
        grid->addWidget(fill, row, 3);
        connect(fill, &QPushButton::clicked, &picker, [this, &picker, user, pass] {
            id->setText(user);
            password->setText(pass);
            picker.accept();
        });
    }
    layout->addLayout(grid);
    if (picker.exec()) submit->setFocus();
}

void LoginDialog::reset() {
    active = nullptr;
    reveal->setChecked(false);
    password->clear();
    id->clear();
    error->hide();
    id->setFocus();
}
