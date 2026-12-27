#include "Window.h"
#include "Workspace.h"
#include "Manage.h"
#include "Planning.h"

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
    auto add = [&](QString name, Ui::LineIcon icon, int id, QBoxLayout *box) {
        auto *b = Ui::button(name, db.admin ? "section" : "task");
        b->setCheckable(true);
        b->setFixedHeight(db.admin ? 34 : 32);
        b->setShortcut(QKeySequence(QString("Ctrl+%1").arg(id + 1)));
        b->setToolTip(name + "  " + b->shortcut().toString(QKeySequence::NativeText));
        if (db.admin) Ui::glyph(b, icon);
        navigation->addButton(b, id);
        box->addWidget(b, db.admin ? 0 : 1);
    };
    if (db.admin) {
        side->addSpacing(8);
        auto *stack = new QStackedWidget;
        add("研究员管理", Ui::LineIcon::People, 0, side);
        add("使用日志", Ui::LineIcon::History, 1, side);
        for (auto kind : {Users, Logs}) {
            auto *page = new ManagementPage(db, kind);
            managementPages << page;
            stack->addWidget(page);
            connect(page, &ManagementPage::changed, this, &Window::refreshData);
        }
        side->addStretch();
        layout->addWidget(stack, 0, 1);
        layout->addWidget(rail, 0, 0);
        connect(navigation, &QButtonGroup::idClicked, stack, &QStackedWidget::setCurrentIndex);
        navigation->button(0)->setChecked(true);
    } else {
        auto *tabs = new QHBoxLayout;
        tabs->setSpacing(2);
        add("路径查询", Ui::LineIcon::Route, 0, tabs);
        add("道路建设", Ui::LineIcon::Network, 1, tabs);
        add("军营选址", Ui::LineIcon::Camp, 2, tabs);
        navigation->button(0)->setChecked(true);
        side->addLayout(tabs);
        side->addWidget(Ui::hairline());
        auto *planning = new PlanningPage(db, navigation, side, this);
        layout->addWidget(planning, 0, 0);
        auto *inset = new QHBoxLayout;
        inset->setContentsMargins(16, 16, 16, 16);
        inset->addWidget(rail, 0, Qt::AlignTop);
        rail->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Maximum);
        inset->addStretch();
        layout->addLayout(inset, 0, 0);
        rail->raise();
        Ui::elevate(rail, 30);
    }
    side->addWidget(Ui::hairline());
    auto *foot = new QHBoxLayout;
    auto *account = Ui::label("", "muted");
    account->setTextFormat(Qt::PlainText);
    account->setText(account->fontMetrics().elidedText(db.account, Qt::ElideMiddle, rail->width() - 86));
    account->setToolTip(db.account);
    auto *logout = Ui::button("", "iconButton");
    logout->setAccessibleName("退出登录");
    logout->setToolTip("退出登录");
    logout->setFixedSize(28, 28);
    Ui::glyph(logout, Ui::LineIcon::Logout);
    connect(logout, &QPushButton::clicked, this, &QDialog::accept);
    foot->addWidget(account, 1);
    foot->addWidget(logout);
    foot->setContentsMargins(6, 0, 2, 0);
    side->addLayout(foot);
}

void Window::refreshData() {
    for (auto *page : managementPages)
        page->refresh();
}

void Window::keyPressEvent(QKeyEvent *event) {
    if (event->key() == Qt::Key_Escape) {
        auto *page = findChild<PlanningPage *>();
        if (page) page->cancelAction();
        return;
    }
    QDialog::keyPressEvent(event);
}
