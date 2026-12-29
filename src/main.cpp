#include "ui/Login.h"
#include "ui/Theme.h"
#include "ui/Window.h"
#include <QIcon>

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setApplicationName("Dazhou");
    app.setApplicationDisplayName("大周防务建设规划系统");
    app.setOrganizationName("cn.course");
#ifndef Q_OS_MACOS
    app.setWindowIcon(QIcon(":/resources/icons/map.svg"));
#endif
#ifdef Q_OS_LINUX
    app.setDesktopFileName("cn.course.dazhou");
#endif
    app.setStyle("Fusion");
    QFont font = app.font();
    font.setWeight(QFont::Normal);
    app.setFont(font);
    UiTheme::instance().restore();

    // 两份数据在整个应用生命周期内共享，退出单个工作区不会重置演示数据。
    Records db, sample;
    sample.demo = true;
    for (auto *store : {&db, &sample}) {
        if (auto reason = store->load(); !reason.isEmpty()) {
            QMessageBox::critical(nullptr, "无法打开系统", reason);
            return 1;
        }
    }

    LoginDialog login(db, sample);
    app.setQuitOnLastWindowClosed(false);
    QObject::connect(&login, &QDialog::rejected, &app, &QApplication::quit);
    // 每次成功登录后以当前 Records 创建对应角色的工作区；返回登录页时释放窗口。
    QObject::connect(&login, &QDialog::accepted, &app, [&] {
        auto *active = login.activeStore();
        auto *window = new Window(*active);
        window->setAttribute(Qt::WA_DeleteOnClose);
        QObject::connect(window, &QDialog::finished, &app, [&, active](int result) {
            if (auto reason = active->logout(); !reason.isEmpty())
                QMessageBox::warning(nullptr, "保存失败", reason);
            if (result == QDialog::Accepted) {
                login.reset();
                login.show();
            } else {
                app.quit();
            }
        });
        window->show();
    });
    login.show();
    return app.exec();
}
