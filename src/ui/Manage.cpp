#include "Manage.h"
#include "Workspace.h"
#include <algorithm>

namespace {
const QString nouns[]{"地域", "道路", "研究员", "日志"};

bool persist(QWidget *parent, Store &db, Store data, const QString &event) {
    if (auto error = db.commit(std::move(data), event); !error.isEmpty()) {
        QMessageBox::warning(parent, "保存失败", error);
        return false;
    }
    return true;
}

bool confirmDelete(QWidget *parent, const QString &message) {
    QMessageBox box(QMessageBox::Warning, "确认删除", message, QMessageBox::NoButton, parent);
    auto *remove = box.addButton("删除", QMessageBox::AcceptRole);
    remove->setObjectName("danger");
    auto *cancel = box.addButton("取消", QMessageBox::RejectRole);
    box.setDefaultButton(cancel);
    box.exec();
    return box.clickedButton() == remove;
}
} // namespace

ManagementPage::ManagementPage(Store &store, Kind type, QWidget *parent) : QWidget(parent), db(store), kind(type) {
    setObjectName("managementPage");
    setAttribute(Qt::WA_StyledBackground, true);
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(22, 18, 22, 16);
    outer->setSpacing(0);
    outer->addWidget(Ui::label(kind == Users ? "研究员" : "使用日志", "panelTitle"));
    outer->addSpacing(14);
    auto *header = new QHBoxLayout;
    header->setSpacing(8);
    searchField = new QLineEdit;
    searchField->setPlaceholderText(kind == Users ? "搜索账号、姓名或籍贯" : "搜索时间、账号或操作");
    searchField->setClearButtonEnabled(false);
    searchField->setAccessibleName(kind == Users ? "搜索研究员" : "搜索日志");
    searchField->setMinimumWidth(220);
    searchField->setMaximumWidth(280);
    searchField->setFixedHeight(32);
    Ui::focusSearch(this, searchField);
    const QColor mutedColor = UiTheme::instance().palette().textMuted;
    QAction *searchIcon =
        searchField->addAction(Ui::lineIcon("search", mutedColor), QLineEdit::LeadingPosition);
    QAction *clearIcon =
        searchField->addAction(Ui::lineIcon("close", mutedColor), QLineEdit::TrailingPosition);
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
    connect(&UiTheme::instance(), &UiTheme::changed, this, [searchIcon, clearIcon] {
        searchIcon->setIcon(Ui::lineIcon("search", UiTheme::instance().palette().textMuted));
        clearIcon->setIcon(Ui::lineIcon("close", UiTheme::instance().palette().textMuted));
    });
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
            if (!editRecord(this, db, Users, -1)) return;
            refresh();
            selectRecord(int(db.users.size()) - 1);
            emit changed();
        });
    }
    outer->addLayout(header);
    outer->addSpacing(16);

    content = new QStackedWidget;
    content->setObjectName("managementCard");
    Array<QString> columns =
        kind == Users ? Array<QString>{"账号", "姓名", "性别", "年龄", "籍贯"} : Array<QString>{"时间", "账号", "操作"};
    table = new QTableWidget(0, columns.size());
    for (int i = 0; i < columns.size(); ++i) table->setHorizontalHeaderItem(i, new QTableWidgetItem(columns[i]));
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->verticalHeader()->hide();
    table->verticalHeader()->setDefaultSectionSize(38);
    table->setShowGrid(false);
    table->setAlternatingRowColors(false);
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
    outer->addWidget(content, 1);

    auto *headerView = table->horizontalHeader();
    headerView->setFixedHeight(36);
    if (kind == Users) {
        for (int column = 0; column < 5; ++column)
            headerView->setSectionResizeMode(column, QHeaderView::Stretch);
    } else {
        headerView->setSectionResizeMode(0, QHeaderView::Fixed);
        headerView->setSectionResizeMode(1, QHeaderView::Fixed);
        headerView->setSectionResizeMode(2, QHeaderView::Stretch);
        table->setColumnWidth(0, 200);
        table->setColumnWidth(1, 140);
    }
    headerView->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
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
        if (index >= 0 && editRecord(this, db, kind, index)) {
            refresh();
            emit changed();
        }
    });
    connect(table, &QTableWidget::cellDoubleClicked, editButton, &QPushButton::click);
    connect(removeButton, &QPushButton::clicked, this, &ManagementPage::removeCurrent);
    connect(table, &QTableWidget::itemSelectionChanged, this, &ManagementPage::updateActions);
    connect(searchField, &QLineEdit::textChanged, this, &ManagementPage::refresh);
    if (kind == Logs)
        connect(accountFilter, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                &ManagementPage::refresh);
    refresh();
}

int ManagementPage::recordIndex(int row) const {
    const auto *cell = table->item(row, 0);
    return cell ? cell->data(Qt::UserRole).toInt() : -1;
}

int ManagementPage::selectedRecord() const {
    return table->selectionModel()->hasSelection() ? recordIndex(table->currentRow()) : -1;
}

void ManagementPage::updateActions() {
    const bool selected = selectedRecord() >= 0;
    editButton->setVisible(selected);
    removeButton->setVisible(selected);
}

int ManagementPage::rowForRecord(int record) const {
    for (int row = 0; row < table->rowCount(); ++row)
        if (recordIndex(row) == record) return row;
    return -1;
}

void ManagementPage::selectRecord(int record) {
    int row = rowForRecord(record);
    if (row < 0 && !searchField->text().isEmpty()) {
        searchField->clear();
        row = rowForRecord(record);
    }
    if (row < 0) return;
    table->selectRow(row);
    table->scrollToItem(table->item(row, 0));
}

void ManagementPage::refresh() {
    const int selected = selectedRecord();
    const QSignalBlocker block(table);
    table->setRowCount(0);
    auto insert = [&](int record, const Array<QString> &values) {
        int row = table->rowCount();
        table->insertRow(row);
        for (int column = 0; column < values.size(); ++column) {
            auto *cell = new QTableWidgetItem(values[column]);
            cell->setToolTip(values[column]);
            if (column == 0) cell->setData(Qt::UserRole, record);
            table->setItem(row, column, cell);
        }
    };
    if (kind == Users) {
        const QString search = searchField->text().trimmed();
        for (int i = 0; i < db.users.size(); ++i) {
            auto user = db.users[i];
            if (user.admin) continue;
            const QString id = user.id;
            const QString name = user.name;
            const QString home = user.home;
            if (!search.isEmpty() && !id.contains(search, Qt::CaseInsensitive) &&
                !name.contains(search, Qt::CaseInsensitive) && !home.contains(search, Qt::CaseInsensitive))
                continue;
            insert(i, {id, name, user.gender, QString::number(user.age), home});
        }
    } else {
        Array<QString> accounts{"全部账号"};
        for (const auto &log : db.logs) {
            const QString account = log.account;
            if (!accounts.contains(account)) accounts.push_back(account);
        }
        const QString wanted = accountFilter->currentText();
        {
            QSignalBlocker blocker(accountFilter);
            accountFilter->clear();
            for (const auto &id : accounts) accountFilter->addItem(id);
            int index = accountFilter->findText(wanted);
            accountFilter->setCurrentIndex(index >= 0 ? index : 0);
        }
        const QString search = searchField->text().trimmed();
        const QString account = accountFilter->currentText();
        for (int i = 0; i < db.logs.size(); ++i) {
            const auto &log = db.logs[i];
            const QString time = log.time;
            const QString owner = log.account;
            const QString event = log.event;
            if (!search.isEmpty() && !time.contains(search, Qt::CaseInsensitive) &&
                !owner.contains(search, Qt::CaseInsensitive) && !event.contains(search, Qt::CaseInsensitive))
                continue;
            if (account != "全部账号" && owner != account) continue;
            insert(i, {time, owner, event});
        }
    }
    const int count = table->rowCount();
    if (kind == Logs) {
        const int total = db.logs.size();
        emptyTitle->setText(total > 0 ? "没有匹配的日志" : "暂无日志");
    } else {
        const int total = int(std::count_if(db.users.begin(), db.users.end(),
                                            [](const User &user) { return !user.admin; }));
        const bool filtering = !searchField->text().trimmed().isEmpty();
        emptyTitle->setText(filtering && total > 0 ? "没有匹配的研究员" : "暂无" + nouns[kind]);
    }
    content->setCurrentWidget(count ? qobject_cast<QWidget *>(table) : content->widget(1));
    if (count) {
        int row = selected >= 0 ? rowForRecord(selected) : -1;
        if (row >= 0)
            table->selectRow(row);
        else {
            table->setCurrentCell(-1, -1);
            table->clearSelection();
        }
    }
    updateActions();
}

void ManagementPage::removeCurrent() {
    int row = table->currentRow();
    int index = selectedRecord();
    if (row < 0 || index < 0) return;
    QString name = table->item(row, 0)->text();
    if (kind == Users) name = table->item(row, 1)->text() + "（" + name + "）";
    QString message;
    if (kind == Logs) {
        QString event = table->item(row, 2)->text();
        if (event.size() > 120) event = event.left(119) + "…";
        message = "确定删除这条日志吗？\n\n时间：" + table->item(row, 0)->text() + "\n账号：" +
                  table->item(row, 1)->text() + "\n操作：" + event;
    } else {
        message = "确定删除" + nouns[kind] + "“" + name + "”吗？";
    }
    if (!confirmDelete(this, message)) return;

    Store data = db;
    if (kind == Users) {
        data.users.removeAt(index);
    } else {
        data.logs.removeAt(index);
    }
    if (persist(this, db, std::move(data), kind == Logs ? QString() : "删除" + nouns[kind] + " " + name)) {
        table->setCurrentCell(-1, -1);
        refresh();
        emit changed();
    }
}

bool removeMapRecord(QWidget *parent, Store &db, Kind kind, int index) {
    QString name;
    int count = 0;
    if (kind == Regions) {
        name = db.name(index);
        count = db.graph.adj[index].size();
    } else {
        name = db.roadName(db.graph.roads[index]);
    }
    QString message = "删除" + nouns[kind] + "“" + name + "”？";
    if (count) message += QString("\n同时删除相连的 %1 条道路。").arg(count);
    if (!confirmDelete(parent, message)) return false;
    Store data = db;
    auto &graph = data.graph;
    if (kind == Regions) {
        data.positions.removeAt(index);
        graph.regions.removeAt(index);
        int kept = 0;
        for (auto road : graph.roads) {
            if (road.a == index || road.b == index) continue;
            if (road.a > index) --road.a;
            if (road.b > index) --road.b;
            graph.roads[kept++] = road;
        }
        while (graph.roads.size() > kept) graph.roads.pop_back();
    } else if (kind == Roads) {
        graph.roads.removeAt(index);
    }
    graph.build();
    return persist(parent, db, std::move(data), "删除" + nouns[kind] + " " + name);
}

namespace {
// 四类表单共用窗口、错误提示和存档流程，各自负责字段与校验。
class Editor : public QDialog {
    Store &db;
    const int row;
    const bool create;
    QFormLayout *form = new QFormLayout;
    QPushButton *save = Ui::button("保存", "primary");
    QLabel *error = Ui::label("", "error");
    QMetaObject::Connection clearError;

    QLineEdit *field(const QString &label, const QString &value);
    QSpinBox *number(const QString &label, int value, int low, int high = 999999);
    QComboBox *combo(const QString &label, const Array<QString> &list, int index);
    void fail(QWidget *invalid, const QString &reason);
    void commit(Store &data, const QString &item = {});

  public:
    Editor(QWidget *parent, Store &store, Kind kind, int index);
    void region(QPointF location);
    void road(int first, int second);
    void userForm();
    void logForm();
};

Editor::Editor(QWidget *parent, Store &store, Kind kind, int index)
    : QDialog(parent), db(store), row(index), create(row < 0) {
    setObjectName("editorDialog");
    setWindowTitle((create ? "新增" : "编辑") + nouns[kind]);
    setMinimumWidth(460);
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(28, 24, 28, 22);
    outer->setSpacing(12);
    form->setRowWrapPolicy(QFormLayout::DontWrapRows);
    form->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    form->setHorizontalSpacing(22);
    form->setVerticalSpacing(11);
    if (kind == Logs) {
        auto *context =
            Ui::label(db.logs[row].time + "  " + db.logs[row].account, "muted");
        context->setTextInteractionFlags(Qt::TextSelectableByMouse);
        outer->addWidget(context);
    }
    outer->addLayout(form);

    error->setParent(this);
    error->setWordWrap(true);
    error->hide();
    outer->addSpacing(2);
    outer->addWidget(Ui::hairline());
    outer->addSpacing(2);
    auto *actions = new QHBoxLayout;
    actions->addStretch();
    auto *cancel = Ui::button("取消");
    cancel->setFixedSize(76, 32);
    save->setFixedSize(76, 32);
    save->setDefault(true);
    actions->addWidget(cancel);
    actions->addWidget(save);
    outer->addLayout(actions);
    QObject::connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
}

void Editor::commit(Store &data, const QString &item) {
    const QString event = item.isEmpty() ? QString() : windowTitle() + " " + item;
    if (persist(this, db, std::move(data), event)) accept();
}

void Editor::fail(QWidget *invalid, const QString &reason) {
    disconnect(clearError);
    if (form->indexOf(error) >= 0) delete form->takeRow(error).fieldItem;
    int index;
    QFormLayout::ItemRole role;
    form->getWidgetPosition(invalid, &index, &role);
    form->insertRow(index + 1, error);
    error->setText(reason);
    error->show();
    invalid->setFocus();
    if (auto *edit = qobject_cast<QLineEdit *>(invalid))
        clearError = QObject::connect(edit, &QLineEdit::textChanged, error, &QWidget::hide);
    else if (auto *text = qobject_cast<QPlainTextEdit *>(invalid))
        clearError = QObject::connect(text, &QPlainTextEdit::textChanged, error, &QWidget::hide);
    else
        clearError = QObject::connect(qobject_cast<QComboBox *>(invalid), &QComboBox::currentIndexChanged,
                                      error, &QWidget::hide);
}

QLineEdit *Editor::field(const QString &label, const QString &value) {
    auto *input = new QLineEdit(value);
    input->setMaxLength(64);
    input->setAccessibleName(label);
    form->addRow(Ui::label(label, "fieldLabel"), input);
    return input;
}

QSpinBox *Editor::number(const QString &label, int value, int low, int high) {
    auto *input = new QSpinBox;
    input->setRange(low, high);
    input->setValue(value);
    input->setAccessibleName(label);
    form->addRow(Ui::label(label, "fieldLabel"), input);
    return input;
}

QComboBox *Editor::combo(const QString &label, const Array<QString> &list, int index) {
    auto *input = new QComboBox;
    for (const auto &text : list) input->addItem(text);
    input->setCurrentIndex(index);
    input->setAccessibleName(label);
    form->addRow(Ui::label(label, "fieldLabel"), input);
    return input;
}

void Editor::region(QPointF location) {
    auto *name = field("地名", create ? QString() : db.name(row));
    auto *supply = number("补给（份）", create ? 0 : db.graph.regions[row].supply, 0);
    connect(save, &QPushButton::clicked, this, [=, this] {
        const QString item = name->text().trimmed();
        if (item.isEmpty()) return fail(name, "请输入地名。");
        for (int i = 0; i < db.graph.regions.size(); ++i)
            if (i != row && db.name(i) == item) return fail(name, "该地名已存在。");
        Store data = db;
        auto &graph = data.graph;
        Region region{item.toStdString(), supply->value()};
        if (create) {
            graph.regions.push_back(region);
            data.positions.push_back(location);
        } else {
            graph.regions[row] = region;
        }
        graph.build();
        commit(data, item);
    });
}

void Editor::road(int first, int second) {
    Array<QString> names;
    for (int i = 0; i < db.positions.size(); ++i)
        names.push_back(db.name(i));
    auto road = create ? Road{first, second, 1, 0} : db.graph.roads[row];
    auto *a = combo("起点", names, road.a), *b = combo("终点", names, road.b);
    auto *length = number("里程（里）", road.length, 1), *risk = number("危险值", road.risk, 0);
    connect(save, &QPushButton::clicked, this, [=, this] {
        Road value{a->currentIndex(), b->currentIndex(), length->value(), risk->value()};
        if (value.a < 0 || value.b < 0 || value.a == value.b) return fail(b, "道路两端必须选择不同地域。");
        if (db.graph.findRoad(value.a, value.b, row) >= 0)
            return fail(b, "这两个地域之间已有道路。");
        const QString item = db.roadName(value);
        Store data = db;
        auto &graph = data.graph;
        if (create)
            graph.roads.push_back(value);
        else
            graph.roads[row] = value;
        graph.build();
        commit(data, item);
    });
}

void Editor::userForm() {
    auto user = create ? User{} : db.users[row];
    auto *id = field("账号", user.id);
    auto *password = field("密码", {});
    password->setEchoMode(QLineEdit::Password);
    if (!create) password->setPlaceholderText("留空则保留原密码");
    auto *reveal = new QCheckBox("显示密码");
    QLineEdit *confirm = nullptr;
    if (create) {
        confirm = field("确认密码", {});
        confirm->setEchoMode(QLineEdit::Password);
    }
    form->addRow(new QLabel, reveal);
    QObject::connect(reveal, &QCheckBox::toggled, this, [password, confirm](bool on) {
        const auto mode = on ? QLineEdit::Normal : QLineEdit::Password;
        password->setEchoMode(mode);
        if (confirm) confirm->setEchoMode(mode);
    });
    auto *name = field("姓名", user.name);
    Array<QString> options{"男", "女", "未填写"};
    auto *gender = combo("性别", options, create ? 2 : options.indexOf(user.gender));
    auto *age = number("年龄", user.age, 1, 150);
    auto *home = field("籍贯", user.home);
    connect(save, &QPushButton::clicked, this, [=, this] {
        const QString item = id->text().trimmed();
        if (item.isEmpty()) return fail(id, "请输入账号。");
        if (create) {
            if (password->text().isEmpty()) return fail(password, "请输入密码。");
            if (confirm->text().isEmpty()) return fail(confirm, "请再次输入密码。");
            if (password->text() != confirm->text()) return fail(confirm, "两次输入的密码不一致。");
        }
        if (name->text().trimmed().isEmpty()) return fail(name, "请输入姓名。");
        if (home->text().trimmed().isEmpty()) return fail(home, "请输入籍贯。");
        for (int i = 0; i < db.users.size(); ++i)
            if ((create || i != row) && db.users[i].id == item) return fail(id, "该账号已存在。");
        Store data = db;
        User updated = create ? User{} : data.users[row];
        updated.id = item;
        updated.name = name->text().trimmed();
        updated.home = home->text().trimmed();
        updated.age = age->value();
        updated.gender = gender->currentText();
        if (!password->text().isEmpty()) Store::setPassword(updated, password->text());
        if (create)
            data.users.push_back(updated);
        else
            data.users[row] = updated;
        commit(data, item);
    });
}

void Editor::logForm() {
    auto *event = new QPlainTextEdit;
    event->setPlainText(db.logs[row].event);
    event->setAccessibleName("操作记录");
    form->addRow(Ui::label("操作记录", "fieldLabel"), event);
    connect(save, &QPushButton::clicked, this, [=, this] {
        if (event->toPlainText().trimmed().isEmpty()) return fail(event, "请输入操作记录。");
        Store data = db;
        data.logs[row].event = event->toPlainText();
        commit(data);
    });
}

} // namespace

bool editRecord(QWidget *parent, Store &db, Kind kind, int row, QPointF location, int first, int second) {
    if (kind == Roads && db.positions.size() < 2) {
        QMessageBox::information(parent, "新增道路", "请先添加至少两个地域。");
        return false;
    }
    Editor editor(parent, db, kind, row);
    switch (kind) {
    case Regions: editor.region(location); break;
    case Roads: editor.road(first, second); break;
    case Users: editor.userForm(); break;
    case Logs: editor.logForm(); break;
    }
    return editor.exec() == QDialog::Accepted;
}
