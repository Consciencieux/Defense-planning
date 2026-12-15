#include "ui/Login.h"
#include "ui/Window.h"

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setApplicationName("Dazhou");
    app.setApplicationDisplayName("大周防务建设规划系统");
    app.setStyle("Fusion");
    QFile style(":/resources/style.qss");
    if (style.open(QIODevice::ReadOnly)) app.setStyleSheet(QString::fromUtf8(style.readAll()));

    Store db, sample;
    sample.demo = true;
    for (auto *store : {&db, &sample}) {
        if (auto reason = store->load(); !reason.isEmpty()) {
            QMessageBox::critical(nullptr, "无法打开系统", reason);
            return 1;
        }
    }

    LoginDialog login(db, sample);
    while (login.exec() == QDialog::Accepted) {
        Store *active = login.activeStore();
        Window window(*active);
        int result = window.exec();
        if (auto reason = active->save("退出登录"); !reason.isEmpty())
            QMessageBox::warning(nullptr, "保存失败", reason);
        if (result != QDialog::Accepted) break;
        login.reset();
    }
    return 0;
}
