#include "Window.h"
#include "Controls.h"
#include "Manage.h"
#include "Planning.h"

Window::Window(Store &store, QWidget *parent) : QDialog(parent), db(store) {
    setWindowTitle("大周防务建设规划系统");
    setWindowFlags(Qt::Window);
    resize(db.admin ? 1000 : 1240, 780);
    setMinimumSize(900, 620);
    auto root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    auto navLayout = new QHBoxLayout;
    navLayout->setContentsMargins(20, 12, 20, 10);
    navLayout->setSpacing(6);
    root->addLayout(navLayout);
    stack = new QStackedWidget;
    navigation = new QButtonGroup(this);
    auto addPage = [&](const QString &name, QWidget *page) {
        int index = stack->addWidget(page);
        auto *button = Ui::button(name);
        button->setProperty("nav", true);
        button->setCheckable(true);
        navigation->addButton(button, index);
        navLayout->addWidget(button);
    };
    if (db.admin) {
        addPage("研究员管理", new ManagementPage(db, Users));
        addPage("使用日志", new ManagementPage(db, Logs));
    } else {
        navLayout->addWidget(Ui::label("路网规划", "sectionTitle"));
        stack->addWidget(new PlanningPage(db, navLayout));
    }
    for (auto *page : stack->findChildren<ManagementPage *>()) {
        managementPages << page;
        connect(page, &ManagementPage::changed, this, &Window::refreshData);
    }
    connect(navigation, &QButtonGroup::idClicked, stack, &QStackedWidget::setCurrentIndex);
    if (db.admin) navigation->button(0)->setChecked(true);
    navLayout->addStretch();
    auto account = Ui::label(db.account, "muted");
    account->setTextFormat(Qt::PlainText);
    account->setMaximumWidth(250);
    account->setToolTip(account->text());
    navLayout->addWidget(account);
    auto logout = Ui::button("退出登录", "textButton");
    navLayout->addWidget(logout);
    connect(logout, &QPushButton::clicked, this, &QDialog::accept);
    root->addWidget(stack, 1);
}

void Window::refreshData() {
    for (auto *page : managementPages)
        page->refresh();
}

void Window::keyPressEvent(QKeyEvent *event) {
    if (event->key() == Qt::Key_Escape) {
        auto *page = qobject_cast<PlanningPage *>(stack->currentWidget());
        if (page && page->connecting()) {
            page->cancelConnection();
            return;
        }
    }
    QDialog::keyPressEvent(event);
}
