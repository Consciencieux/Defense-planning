#include "ui/Window.h"

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setApplicationName("Dazhou");
    app.setStyle("Fusion");
    QFile style(":/resources/style.qss");
    if (style.open(QIODevice::ReadOnly)) app.setStyleSheet(QString::fromUtf8(style.readAll()));
    Store db, sample;
    sample.demo = true;
    for (auto store : {&db, &sample}) {
        if (auto reason = store->load(); !reason.isEmpty()) {
            QMessageBox::critical(nullptr, "无法打开舆图", reason);
            return 1;
        }
    }
    QDialog login;
    login.setWindowTitle("大周防务建设规划系统");
    login.resize(960, 530);
    auto layout = new QHBoxLayout(&login);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    auto preview = new Atlas(sample);
    preview->setAttribute(Qt::WA_TransparentForMouseEvents);
    preview->setMinimumSize(420, 340);
    preview->setFocusPolicy(Qt::NoFocus);
    layout->addWidget(preview, 1);
    auto panel = new QWidget;
    panel->setFixedWidth(358);
    layout->addWidget(panel);
    auto form = new QVBoxLayout(panel);
    form->setContentsMargins(30, 28, 30, 28);
    form->setSpacing(12);
    auto heading = [&](QString text, QString style) {
        auto label = new QLabel(text);
        label->setObjectName(style);
        form->addWidget(label);
    };
    form->addStretch();
    heading("账号登录", "title");
    auto id = new QLineEdit;
    auto password = new QLineEdit;
    id->setPlaceholderText("账号");
    password->setPlaceholderText("密码");
    password->setEchoMode(QLineEdit::Password);
    form->addWidget(id);
    form->addWidget(password);
    auto error = new QLabel;
    error->setObjectName("error");
    error->setWordWrap(true);
    form->addWidget(error);
    error->hide();
    auto submit = button("登录", "primary");
    submit->setDefault(true);
    form->addWidget(submit);
    form->addSpacing(12);
    heading("演示账号", "section");
    heading("演示数据仅在本次运行期间保留。", "muted");
    Store *active = &db;
    auto enter = [&](Store &store) {
        QString reason;
        if (!store.login(id->text().trimmed(), password->text()))
            reason = "账号或密码有误";
        else
            reason = store.save("登录");
        if (!reason.isEmpty()) {
            error->setText(reason);
            error->show();
            return;
        }
        active = &store;
        login.accept();
    };
    QObject::connect(submit, &QPushButton::clicked, &login, [&] { enter(db); });
    for (auto edit : {id, password})
        QObject::connect(edit, &QLineEdit::textChanged, error, &QLabel::hide);
    for (bool manager : {false, true}) {
        auto launch = button(manager ? "管理员演示" : "研究员演示");
        launch->setText(manager ? "管理员    研究员管理和使用日志" : "研究员    路网规划和地图编辑");
        form->addWidget(launch);
        QObject::connect(launch, &QPushButton::clicked, &login, [&, manager] {
            id->setText(manager ? "admin" : "zhou");
            password->setText(manager ? "admin123" : "zhou123");
            enter(sample);
        });
    }
    auto defaults = button("查看初始账号", "lookup");
    form->addWidget(defaults);
    QObject::connect(defaults, &QPushButton::clicked, &login, [&] {
        QDialog picker(&login);
        picker.setWindowTitle("初始账号");
        auto grid = new QGridLayout(&picker);
        grid->setContentsMargins(24, 22, 24, 22);
        grid->setHorizontalSpacing(22);
        QStringList labels{"身份", "账号", "初始密码"};
        for (int i = 0; i < 3; ++i)
            grid->addWidget(new QLabel(labels[i]), 0, i);
        for (bool manager : {false, true}) {
            int row = manager ? 2 : 1;
            QString user = manager ? "admin" : "zhou", pass = manager ? "admin123" : "zhou123";
            grid->addWidget(new QLabel(manager ? "管理员" : "研究员"), row, 0);
            grid->addWidget(new QLabel(user), row, 1);
            grid->addWidget(new QLabel(pass), row, 2);
            auto fill = button("填入");
            grid->addWidget(fill, row, 3);
            QObject::connect(fill, &QPushButton::clicked, &picker, [&, user, pass] {
                id->setText(user);
                password->setText(pass);
                picker.accept();
            });
        }
        picker.exec();
    });
    form->addStretch();
    while (login.exec() == QDialog::Accepted) {
        password->clear();
        id->clear();
        error->hide();
        Window window(*active);
        auto logout = window.exec();
        auto reason = active->save("退出登录");
        if (!reason.isEmpty()) QMessageBox::warning(nullptr, "保存失败", reason);
        if (logout != QDialog::Accepted) break;
        preview->viewport()->update();
        id->setFocus();
    }
    return 0;
}
