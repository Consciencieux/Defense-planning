#include "ui/Login.h"
#include "ui/Window.h"
#include "ui/Theme.h"
#include "map/Terrain.h"

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setApplicationName("Dazhou");
    app.setApplicationDisplayName("大周防务建设规划系统");
    app.setOrganizationName("cn.course");
    app.setStyle("Fusion");
    QFont font = app.font();
    font.setWeight(QFont::Normal);
    app.setFont(font);
    prepareTerrain();
    UiTheme::instance().restore();

    Store db, sample;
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
    QObject::connect(&login, &QDialog::accepted, &app, [&] {
        auto *active = login.activeStore();
        auto *window = new Window(*active);
        window->setAttribute(Qt::WA_DeleteOnClose);
        QObject::connect(window, &QDialog::finished, &app, [&, active](int result) {
            if (auto reason = active->save("退出登录"); !reason.isEmpty())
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
