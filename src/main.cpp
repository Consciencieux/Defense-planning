#include "ui/Window.h"

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setApplicationName("Dazhou");
    app.setStyle("Fusion");
    QFile style(":/resources/style.qss");
    if (style.open(QIODevice::ReadOnly)) app.setStyleSheet(QString::fromUtf8(style.readAll()));
    Store db;
    if (auto error = db.load(); !error.isEmpty()) {
        QMessageBox::critical(nullptr, "无法打开舆图", error);
        return 1;
    }
    QDialog login;
    login.setWindowTitle("大周防务建设规划系统");
    login.setFixedWidth(420);
    auto layout = new QVBoxLayout(&login);
    layout->setContentsMargins(40, 38, 40, 38);
    layout->setSpacing(14);
    auto title = new QLabel("大周防务建设规划系统");
    title->setObjectName("title");
    layout->addWidget(title);
    auto id = new QLineEdit;
    auto password = new QLineEdit;
    id->setPlaceholderText("账号");
    password->setPlaceholderText("密码");
    password->setEchoMode(QLineEdit::Password);
    layout->addWidget(id);
    layout->addWidget(password);
    auto submit = button("登录", "primary");
    submit->setDefault(true);
    layout->addWidget(submit);
    auto error = new QLabel;
    error->setObjectName("error");
    error->setWordWrap(true);
    layout->addWidget(error);
    QObject::connect(submit, &QPushButton::clicked, &login, [&] {
        if (!db.login(id->text().trimmed(), password->text())) {
            error->setText("账号或密码有误");
            return;
        }
        auto reason = db.save("登录");
        if (!reason.isEmpty()) {
            error->setText(reason);
            return;
        }
        login.accept();
    });
    while (login.exec() == QDialog::Accepted) {
        password->clear();
        error->clear();
        Window window(db);
        auto logout = window.exec();
        auto reason = db.save("退出登录");
        if (!reason.isEmpty()) QMessageBox::warning(nullptr, "保存失败", reason);
        if (logout != QDialog::Accepted) break;
        id->setFocus();
    }
    return 0;
}
