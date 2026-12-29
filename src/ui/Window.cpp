#include "Window.h"
#include "Manage.h"
#include "Planning.h"
#include "Workspace.h"

Window::Window(Store &db, QWidget *parent) : QDialog(parent) {
    setWindowTitle("大周防务建设规划系统");
    setWindowFlags(Qt::Window);
    resize(1280, 800);
    setMinimumSize(1040, 680);
    auto *layout = new QGridLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    auto *rail = new QFrame;
    rail->setObjectName(db.admin ? "adminRail" : "plannerRail");
    rail->setFixedWidth(db.admin ? 208 : 336);
    auto *side = new QVBoxLayout(rail);
    side->setContentsMargins(15, 15, 15, 11);
    side->setSpacing(10);
    auto *brand = Ui::identity();
    brand->setContentsMargins(4, 1, 2, 4);
    side->addLayout(brand);
    auto *navigation = new QButtonGroup(this);
    auto add = [&](QString name, int id, QBoxLayout *box) {
        auto *b = Ui::button(name, db.admin ? "section" : "task");
        b->setCheckable(true);
        b->setFixedHeight(db.admin ? 34 : 32);
        b->setShortcut(QKeySequence(QString("Ctrl+%1").arg(id + 1)));
        b->setToolTip(name + "  " + b->shortcut().toString(QKeySequence::NativeText));
        navigation->addButton(b, id);
        box->addWidget(b, db.admin ? 0 : 1);
        return b;
    };
    const int accountWidth = db.admin ? rail->width() - 86 : 180;
    auto *account = Ui::button("", "accountMenu");
    const QString &displayAccount = db.account;
    account->setText(account->fontMetrics().elidedText(displayAccount, Qt::ElideMiddle, accountWidth).replace("&", "&&"));
    account->setAccessibleName("账号菜单：" + displayAccount);
    account->setToolTip(displayAccount);
    account->setFixedHeight(36);
    account->setIconSize(QSize(20, 20));
    Ui::glyph(account, "user");

    auto *menu = new QMenu(account);
    menu->setObjectName("accountOptions");
    auto *appearance = menu->addAction(QString(), [] { UiTheme::instance().toggle(); });
    menu->addSeparator();
    auto *logout = menu->addAction("退出登录", this, &QDialog::accept);
    connect(menu, &QMenu::aboutToShow, account, [account] { account->setDown(true); });
    connect(menu, &QMenu::aboutToHide, account, [account] { account->setDown(false); });
    connect(account, &QPushButton::clicked, menu, [account, menu, appearance, logout] {
        auto &theme = UiTheme::instance();
        const auto color = theme.palette().textMuted;
        appearance->setText(theme.dark() ? "切换浅色模式" : "切换深色模式");
        appearance->setIcon(Ui::lineIcon(theme.dark() ? "sun" : "moon", color));
        logout->setIcon(Ui::lineIcon("logout", color));
        menu->setMinimumWidth(qMax(156, account->width()));
        menu->popup(account->mapToGlobal(QPoint(0, -menu->sizeHint().height() - 8)));
    });
    if (db.admin) {
        side->addSpacing(8);
        auto *stack = new QStackedWidget;
        Ui::glyph(add("研究员管理", 0, side), "people");
        Ui::glyph(add("使用日志", 1, side), "history");
        auto *users = new ManagementPage(db, Users);
        auto *logs = new ManagementPage(db, Logs);
        stack->addWidget(users);
        stack->addWidget(logs);
        connect(users, &ManagementPage::changed, logs, &ManagementPage::refresh);
        side->addStretch();
        side->addWidget(Ui::hairline());
        side->addWidget(account);
        layout->addWidget(stack, 0, 1);
        layout->addWidget(rail, 0, 0);
        connect(navigation, &QButtonGroup::idClicked, stack, &QStackedWidget::setCurrentIndex);
        navigation->button(0)->setChecked(true);
    } else {
        auto *tabs = new QHBoxLayout;
        tabs->setSpacing(2);
        add("路径查询", 0, tabs);
        add("道路建设", 1, tabs);
        add("军营选址", 2, tabs);
        navigation->button(0)->setChecked(true);
        side->addLayout(tabs);
        side->addWidget(Ui::hairline());
        auto *planning = new PlanningPage(db, navigation, side, this);
        layout->addWidget(planning, 0, 0);
        auto *accountBar = new QFrame;
        accountBar->setObjectName("mapBar");
        auto *foot = new QHBoxLayout(accountBar);
        foot->setContentsMargins(4, 4, 4, 4);
        foot->addWidget(account);
        accountBar->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);

        auto *inset = new QVBoxLayout;
        inset->setContentsMargins(16, 16, 16, 18);
        inset->setSpacing(12);
        rail->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Maximum);
        inset->addWidget(rail, 0, Qt::AlignLeft | Qt::AlignTop);
        inset->addStretch();
        inset->addWidget(accountBar, 0, Qt::AlignLeft | Qt::AlignBottom);
        layout->addLayout(inset, 0, 0);
        rail->raise();
        accountBar->raise();
    }
}

void Window::keyPressEvent(QKeyEvent *event) {
    if (event->key() == Qt::Key_Escape) {
        auto *page = findChild<PlanningPage *>();
        if (page) page->cancelAction();
        return;
    }
    QDialog::keyPressEvent(event);
}
