#include "Manage.h"
#include "Editor.h"
#include "Workspace.h"

namespace {
const QString nouns[]{"研究员", "日志"};
}

ManagementPage::ManagementPage(Store &store, Kind type, QWidget *parent) : QWidget(parent), db(store), kind(type) {
    setObjectName("managementPage");
    setAttribute(Qt::WA_StyledBackground, true);
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(22, 18, 22, 16);
    outer->setSpacing(0);
    outer->addWidget(Ui::label(kind == Users ? "研究员" : "使用日志", "panelTitle"));
    outer->addSpacing(14);
    outer->addLayout(buildToolbar());
    outer->addSpacing(16);
    outer->addWidget(buildTable(), 1);
    bindActions();
    refresh();
}

QHBoxLayout *ManagementPage::buildToolbar() {
    auto *header = new QHBoxLayout;
    header->setSpacing(8);
    searchField = new QLineEdit;
    searchField->setPlaceholderText(kind == Users ? "搜索账号、姓名或籍贯" : "搜索时间、账号或操作");
    searchField->setAccessibleName(kind == Users ? "搜索研究员" : "搜索日志");
    searchField->setMinimumWidth(220);
    searchField->setMaximumWidth(280);
    searchField->setFixedHeight(32);
    Ui::focusSearch(this, searchField);
    auto *searchIcon = searchField->addAction(QIcon(), QLineEdit::LeadingPosition);
    auto *clearIcon = searchField->addAction(QIcon(), QLineEdit::TrailingPosition);
    auto updateIcons = [=] {
        const auto &color = UiTheme::instance().palette().textMuted;
        searchIcon->setIcon(Ui::lineIcon("search", color));
        clearIcon->setIcon(Ui::lineIcon("close", color));
    };
    updateIcons();
    connect(&UiTheme::instance(), &UiTheme::changed, this, updateIcons);
    clearIcon->setVisible(false);
    clearIcon->setToolTip("清除搜索");
    connect(clearIcon, &QAction::triggered, searchField, &QLineEdit::clear);
    connect(searchField, &QLineEdit::textChanged, this,
            [clearIcon](const QString &text) { clearIcon->setVisible(!text.isEmpty()); });
    header->addWidget(searchField);
    if (kind == Logs) {
        accountFilter = new QComboBox;
        accountFilter->addItem("全部账号");
        accountFilter->setAccessibleName("按账号筛选日志");
        accountFilter->setMinimumWidth(118);
        accountFilter->setFixedHeight(32);
        header->addWidget(accountFilter);
    }
    header->addStretch();
    editButton = Ui::button("编辑");
    removeButton = Ui::button("删除", "danger");
    for (auto *button : {editButton, removeButton}) button->setFixedHeight(32);
    header->addWidget(editButton);
    header->addWidget(removeButton);
    if (kind == Users) {
        auto *addButton = Ui::button("新增研究员", "primary");
        addButton->setFixedHeight(32);
        addButton->setIconSize(QSize(14, 14));
        auto updateIcon = [addButton] {
            addButton->setIcon(Ui::lineIcon("plus", UiTheme::instance().palette().accentButtonText));
        };
        updateIcon();
        connect(&UiTheme::instance(), &UiTheme::changed, addButton, updateIcon);
        header->addWidget(addButton);
        connect(addButton, &QPushButton::clicked, this, [this] {
            if (!editUser(-1)) return;
            const int added = db.users.size() - 1;
            refreshTable(added);
            if (selectedRecord() != added) {
                QSignalBlocker block(searchField);
                searchField->clear();
                refreshTable(added);
            }
            emit changed();
        });
    }
    return header;
}

QWidget *ManagementPage::buildTable() {
    content = new QStackedWidget;
    content->setObjectName("managementCard");
    const QString userColumns[]{"账号", "姓名", "性别", "年龄", "籍贯"};
    const QString logColumns[]{"时间", "账号", "操作"};
    const Array<QString> columns = kind == Users ? Array(userColumns) : Array(logColumns);
    table = new QTableWidget(0, columns.size());
    for (int i = 0; i < columns.size(); ++i) table->setHorizontalHeaderItem(i, new QTableWidgetItem(columns[i]));
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->verticalHeader()->hide();
    table->verticalHeader()->setDefaultSectionSize(38);
    table->setShowGrid(false);
    table->setFocusPolicy(Qt::StrongFocus);
    table->setAccessibleName(nouns[kind]);
    for (auto key : {Qt::Key_Return, Qt::Key_Enter}) {
        auto shortcut = new QShortcut(QKeySequence(key), table);
        shortcut->setContext(Qt::WidgetShortcut);
        connect(shortcut, &QShortcut::activated, editButton, &QPushButton::click);
    }
    content->addWidget(table);

    auto *empty = new QFrame;
    empty->setObjectName("emptyState");
    auto *emptyLayout = new QVBoxLayout(empty);
    emptyLayout->setAlignment(Qt::AlignCenter);
    emptyTitle = Ui::label("暂无" + nouns[kind], "sectionTitle");
    emptyTitle->setAlignment(Qt::AlignCenter);
    emptyLayout->addWidget(emptyTitle);
    content->addWidget(empty);

    auto *headerView = table->horizontalHeader();
    headerView->setFixedHeight(36);
    if (kind == Users) {
        headerView->setSectionResizeMode(QHeaderView::Stretch);
    } else {
        headerView->setSectionResizeMode(0, QHeaderView::Fixed);
        headerView->setSectionResizeMode(1, QHeaderView::Fixed);
        headerView->setSectionResizeMode(2, QHeaderView::Stretch);
        table->setColumnWidth(0, 200);
        table->setColumnWidth(1, 140);
    }
    headerView->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    return content;
}

void ManagementPage::bindActions() {
    table->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(table, &QWidget::customContextMenuRequested, this, [this](QPoint point) {
        auto *item = table->itemAt(point);
        if (!item) return;
        table->selectRow(item->row());
        QMenu menu(this);
        menu.addAction("编辑", editButton, &QPushButton::click);
        menu.addAction("删除", removeButton, &QPushButton::click);
        menu.exec(table->viewport()->mapToGlobal(point));
    });

    connect(editButton, &QPushButton::clicked, this, [this] {
        const int index = selectedRecord();
        if (index >= 0 && (kind == Users ? editUser(index) : editLog(index))) {
            refreshTable(index);
            emit changed();
        }
    });
    connect(table, &QTableWidget::cellDoubleClicked, editButton, &QPushButton::click);
    connect(removeButton, &QPushButton::clicked, this, &ManagementPage::removeCurrent);
    connect(table, &QTableWidget::itemSelectionChanged, this, &ManagementPage::updateActions);
    auto refilter = [this] { refreshTable(selectedRecord()); };
    connect(searchField, &QLineEdit::textChanged, this, refilter);
    if (kind == Logs)
        connect(accountFilter, QOverload<int>::of(&QComboBox::currentIndexChanged), this, refilter);
}

// 表格行经过筛选，不能把当前可见行号直接当作存储记录下标。
int ManagementPage::selectedRecord() const {
    auto *cell = table->item(table->currentRow(), 0);
    return cell && cell->isSelected() ? cell->data(Qt::UserRole).toInt() : -1;
}

void ManagementPage::updateActions() {
    const bool selected = selectedRecord() >= 0;
    editButton->setVisible(selected);
    removeButton->setVisible(selected);
}

// 外部数据改变可能使数组下标移动，因此刷新时清除旧选择。
void ManagementPage::refresh() {
    refreshTable(-1);
}

// 筛选仅重建可见行；每行首个单元格的 UserRole 保存原记录下标。
void ManagementPage::refreshTable(int selected) {
    const QSignalBlocker block(table);
    table->setRowCount(0);
    const QString search = searchField->text().trimmed();
    auto matches = [&](const QString &text) { return text.contains(search, Qt::CaseInsensitive); };
    bool hasRecords = false;
    auto insert = [&](int record, const QString *values) {
        int row = table->rowCount();
        table->insertRow(row);
        for (int column = 0; column < table->columnCount(); ++column) {
            auto *cell = new QTableWidgetItem(values[column]);
            cell->setToolTip(values[column]);
            if (column == 0) cell->setData(Qt::UserRole, record);
            table->setItem(row, column, cell);
        }
        if (record == selected) table->selectRow(row);
    };
    if (kind == Users) {
        for (int i = 0; i < db.users.size(); ++i) {
            const auto &u = db.users[i];
            if (u.admin) continue;
            hasRecords = true;
            if (!matches(u.id) && !matches(u.name) && !matches(u.home)) continue;
            const QString fields[]{u.id, u.name, u.gender, QString::number(u.age), u.home};
            insert(i, fields);
        }
    } else {
        QSignalBlocker filterBlock(accountFilter);
        const QString wanted = accountFilter->currentText();
        accountFilter->clear();
        accountFilter->addItem("全部账号");
        for (const auto &log : db.logs)
            if (accountFilter->findText(log.account) < 0) accountFilter->addItem(log.account);
        accountFilter->setCurrentText(wanted);
        hasRecords = !db.logs.empty();
        for (int i = 0; i < db.logs.size(); ++i) {
            const auto &log = db.logs[i];
            if (accountFilter->currentIndex() > 0 && log.account != accountFilter->currentText()) continue;
            if (!matches(log.time) && !matches(log.account) && !matches(log.event)) continue;
            const QString fields[]{log.time, log.account, log.event};
            insert(i, fields);
        }
    }
    emptyTitle->setText((hasRecords ? "没有匹配的" : "暂无") + nouns[kind]);
    content->setCurrentIndex(table->rowCount() ? 0 : 1);
    if (auto *item = table->currentItem()) table->scrollToItem(item);
    updateActions();
}

void ManagementPage::removeCurrent() {
    int index = selectedRecord();
    if (index < 0) return;
    QString message, name;
    if (kind == Logs) {
        const auto &log = db.logs[index];
        QString event = log.event;
        if (event.size() > 120) event = event.left(119) + "…";
        message = "确定删除这条日志吗？\n\n时间：" + log.time + "\n账号：" + log.account + "\n操作：" + event;
    } else {
        const auto &user = db.users[index];
        name = user.name + "（" + user.id + "）";
        message = "确定删除研究员“" + name + "”吗？";
    }
    if (!confirmDelete(this, message)) return;

    const QString error = kind == Logs ? db.removeLog(index)
                                       : db.removeUser(index, "删除" + nouns[kind] + " " + name);
    if (saved(this, error)) {
        refreshTable(-1);
        emit changed();
    }
}

// row 为 -1 时新增账号；编辑时允许密码留空，保留原密码摘要。
bool ManagementPage::editUser(int row) {
    const bool create = row < 0;
    Editor dialog(this, create ? "新增研究员" : "编辑研究员");
    const auto user = create ? User{} : db.users[row];
    auto *id = dialog.field("账号", user.id);
    auto *password = dialog.field("密码", {});
    password->setEchoMode(QLineEdit::Password);
    if (!create) password->setPlaceholderText("留空则保留原密码");
    auto *reveal = new QCheckBox("显示密码");
    QLineEdit *confirm = nullptr;
    if (create) {
        confirm = dialog.field("确认密码", {});
        confirm->setEchoMode(QLineEdit::Password);
    }
    dialog.form->addRow(new QLabel, reveal);
    QObject::connect(reveal, &QCheckBox::toggled, &dialog, [password, confirm](bool on) {
        const auto mode = on ? QLineEdit::Normal : QLineEdit::Password;
        password->setEchoMode(mode);
        if (confirm) confirm->setEchoMode(mode);
    });
    auto *name = dialog.field("姓名", user.name);
    const QString genders[]{"男", "女", "未填写"};
    const Array<QString> options(genders);
    auto *gender = dialog.combo("性别", options, create ? 2 : options.indexOf(user.gender));
    auto *age = dialog.number("年龄", user.age, 1, 150);
    auto *home = dialog.field("籍贯", user.home);
    connect(dialog.save, &QPushButton::clicked, &dialog, [&] {
        const QString item = id->text().trimmed();
        if (item.isEmpty()) return dialog.fail(id, "请输入账号。");
        if (create) {
            if (password->text().isEmpty()) return dialog.fail(password, "请输入密码。");
            if (confirm->text().isEmpty()) return dialog.fail(confirm, "请再次输入密码。");
            if (password->text() != confirm->text()) return dialog.fail(confirm, "两次输入的密码不一致。");
        }
        if (name->text().trimmed().isEmpty()) return dialog.fail(name, "请输入姓名。");
        if (home->text().trimmed().isEmpty()) return dialog.fail(home, "请输入籍贯。");
        for (int i = 0; i < db.users.size(); ++i)
            if ((create || i != row) && db.users[i].id == item) return dialog.fail(id, "该账号已存在。");
        User updated = user;
        updated.id = item;
        updated.name = name->text().trimmed();
        updated.home = home->text().trimmed();
        updated.age = age->value();
        updated.gender = gender->currentText();
        if (!password->text().isEmpty()) Store::setPassword(updated, password->text());
        if (saved(&dialog, db.saveUser(row, updated, dialog.description(item)))) dialog.accept();
    });
    return dialog.exec() == QDialog::Accepted;
}

// 时间、账号已由日志记录决定，弹窗仅提供操作内容的编辑。
bool ManagementPage::editLog(int row) {
    Editor dialog(this, "编辑日志", db.logs[row].time + "  " + db.logs[row].account);
    auto *event = new QPlainTextEdit;
    event->setPlainText(db.logs[row].event);
    event->setAccessibleName("操作记录");
    dialog.form->addRow(Ui::label("操作记录", "fieldLabel"), event);
    connect(dialog.save, &QPushButton::clicked, &dialog, [&] {
        if (event->toPlainText().trimmed().isEmpty()) return dialog.fail(event, "请输入操作记录。");
        if (saved(&dialog, db.editLog(row, event->toPlainText()))) dialog.accept();
    });
    return dialog.exec() == QDialog::Accepted;
}
