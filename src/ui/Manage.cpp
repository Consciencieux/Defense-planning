#include "Manage.h"
#include "Controls.h"
#include <algorithm>

namespace {
const QStringList nouns{"地域", "道路", "研究员", "日志"};
const QList<QStringList> headers{{"地名", "补给（份）", "相连道路数"},
                                 {"地域一", "地域二", "里程（里）", "危险值"},
                                 {"账号", "姓名", "性别", "年龄", "籍贯"},
                                 {"时间", "账号", "操作"}};

bool numericColumn(Kind kind, int column) {
    return (kind == Regions && column > 0) || (kind == Roads && column > 1) ||
           (kind == Users && column == 3);
}

bool persist(QWidget *parent, Store &db, Store data, const QString &event) {
    if (auto error = data.save(event); !error.isEmpty()) {
        QMessageBox::warning(parent, "保存失败", error);
        return false;
    }
    db = std::move(data);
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
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(20, 6, 20, 20);
    outer->setSpacing(18);

    auto *header = new QHBoxLayout;
    countLabel = Ui::label("", "count");
    if (kind == Logs) countLabel->setMinimumWidth(150);
    header->addWidget(countLabel);
    if (kind == Logs) {
        searchField = new QLineEdit;
        searchField->setPlaceholderText("搜索时间、账号或操作");
        searchField->setClearButtonEnabled(true);
        searchField->setAccessibleName("搜索日志");
        searchField->setMinimumWidth(190);
        header->addWidget(searchField);
        accountFilter = new QComboBox;
        accountFilter->addItem("全部账号");
        accountFilter->setAccessibleName("按账号筛选日志");
        accountFilter->setMinimumWidth(110);
        header->addWidget(accountFilter);
    }
    header->addStretch();
    editButton = Ui::button("编辑");
    removeButton = Ui::button("删除", "danger");
    addButton = Ui::button("新增" + nouns[kind], "primary");
    addButton->setVisible(kind != Logs);
    header->addWidget(editButton);
    header->addWidget(removeButton);
    header->addWidget(addButton);
    outer->addLayout(header);

    content = new QStackedWidget;
    table = new QTableWidget(0, headers[kind].size());
    table->setHorizontalHeaderLabels(headers[kind]);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->verticalHeader()->hide();
    table->verticalHeader()->setDefaultSectionSize(44);
    table->setShowGrid(false);
    table->setAlternatingRowColors(true);
    table->setFocusPolicy(Qt::StrongFocus);
    table->setAccessibleName(nouns[kind]);
    for (auto key : {Qt::Key_Return, Qt::Key_Enter}) {
        auto shortcut = new QShortcut(QKeySequence(key), table);
        shortcut->setContext(Qt::WidgetShortcut);
        connect(shortcut, &QShortcut::activated, editButton, &QPushButton::click);
    }
    content->addWidget(table);

    auto *empty = new QFrame;
    empty->setProperty("card", true);
    auto *emptyLayout = new QVBoxLayout(empty);
    emptyLayout->setAlignment(Qt::AlignCenter);
    emptyTitle = Ui::label("暂无" + nouns[kind], "sectionTitle");
    emptyTitle->setAlignment(Qt::AlignCenter);
    emptyLayout->addWidget(emptyTitle);
    content->addWidget(empty);
    outer->addWidget(content, 1);

    auto *headerView = table->horizontalHeader();
    if (kind == Regions) {
        headerView->setSectionResizeMode(0, QHeaderView::Stretch);
        headerView->setSectionResizeMode(1, QHeaderView::Fixed);
        headerView->setSectionResizeMode(2, QHeaderView::Fixed);
        table->setColumnWidth(1, 160);
        table->setColumnWidth(2, 160);
    } else if (kind == Roads) {
        headerView->setSectionResizeMode(0, QHeaderView::Stretch);
        headerView->setSectionResizeMode(1, QHeaderView::Stretch);
        for (int column : {2, 3}) {
            headerView->setSectionResizeMode(column, QHeaderView::Fixed);
            table->setColumnWidth(column, 140);
        }
    } else if (kind == Users) {
        for (int column = 0; column < 5; ++column)
            headerView->setSectionResizeMode(column, QHeaderView::Fixed);
        headerView->setSectionResizeMode(4, QHeaderView::Stretch);
        table->setColumnWidth(0, 150);
        table->setColumnWidth(1, 140);
        table->setColumnWidth(2, 90);
        table->setColumnWidth(3, 90);
    } else {
        headerView->setSectionResizeMode(0, QHeaderView::Fixed);
        headerView->setSectionResizeMode(1, QHeaderView::Fixed);
        headerView->setSectionResizeMode(2, QHeaderView::Stretch);
        table->setColumnWidth(0, 190);
        table->setColumnWidth(1, 130);
    }
    headerView->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    for (int column = 0; column < table->columnCount(); ++column) {
        auto *item = table->horizontalHeaderItem(column);
        if (item)
            item->setTextAlignment(numericColumn(kind, column) ? Qt::AlignRight | Qt::AlignVCenter
                                                               : Qt::AlignLeft | Qt::AlignVCenter);
    }

    connect(addButton, &QPushButton::clicked, this, [this] {
        if (!editRecord(this, db, kind, -1)) return;
        int newRecord = kind == Regions ? db.graph.regions.size() - 1
                        : kind == Roads ? db.graph.roads.size() - 1
                                        : db.users.size() - 1;
        refresh();
        if (newRecord >= 0) selectRecord(newRecord);
        emit changed();
    });
    connect(editButton, &QPushButton::clicked, this, [this] {
        if (table->currentRow() >= 0 && editRecord(this, db, kind, recordIndex(table->currentRow()))) {
            refresh();
            emit changed();
        }
    });
    connect(table, &QTableWidget::cellDoubleClicked, editButton, &QPushButton::click);
    connect(removeButton, &QPushButton::clicked, this, &ManagementPage::removeCurrent);
    connect(table, &QTableWidget::itemSelectionChanged, this, [this] {
        bool selected = table->currentRow() >= 0;
        editButton->setEnabled(selected);
        removeButton->setEnabled(selected);
    });
    if (kind == Logs) {
        connect(searchField, &QLineEdit::textChanged, this, &ManagementPage::refresh);
        connect(accountFilter, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                &ManagementPage::refresh);
    }
    refresh();
}

int ManagementPage::recordIndex(int row) const {
    if (kind == Users) return userIndexes.value(row, -1);
    if (kind == Logs) return logIndexes.value(row, -1);
    return row;
}

int ManagementPage::rowForRecord(int record) const {
    for (int row = 0; row < table->rowCount(); ++row)
        if (recordIndex(row) == record) return row;
    return -1;
}

void ManagementPage::selectRecord(int record) {
    int row = rowForRecord(record);
    if (row < 0 && table->rowCount() > 0) row = 0;
    if (row < 0) return;
    table->selectRow(row);
    table->scrollToItem(table->item(row, 0));
}

void ManagementPage::refresh() {
    int selected = -1;
    if (table->currentRow() >= 0) selected = recordIndex(table->currentRow());
    table->setRowCount(0);
    userIndexes.clear();
    logIndexes.clear();
    auto insert = [&](const QStringList &values) {
        int row = table->rowCount();
        table->insertRow(row);
        for (int column = 0; column < values.size(); ++column) {
            auto *cell = new QTableWidgetItem(values[column]);
            cell->setToolTip(values[column]);
            cell->setTextAlignment(numericColumn(kind, column) ? Qt::AlignRight | Qt::AlignVCenter
                                                               : Qt::AlignLeft | Qt::AlignVCenter);
            table->setItem(row, column, cell);
        }
    };
    auto &graph = db.graph;
    if (kind == Regions) {
        for (int i = 0; i < int(graph.regions.size()); ++i)
            insert({db.name(i), QString::number(graph.regions[i].supply), QString::number(graph.adj[i].size())});
    } else if (kind == Roads) {
        for (auto road : graph.roads)
            insert({db.name(road.a), db.name(road.b), QString::number(road.length), QString::number(road.risk)});
    } else if (kind == Users) {
        for (int i = 0; i < db.users.size(); ++i) {
            auto user = db.users[i];
            if (user["admin"].toBool()) continue;
            userIndexes << i;
            insert({user["id"].toString(), user["name"].toString(), user["gender"].toString(),
                    QString::number(user["age"].toInt()), user["home"].toString()});
        }
    } else {
        QStringList accounts{"全部账号"};
        for (const auto &log : db.logs) {
            const QString account = log["account"].toString();
            if (!accounts.contains(account)) accounts << account;
        }
        const QString wanted = accountFilter->currentText();
        {
            QSignalBlocker blocker(accountFilter);
            accountFilter->clear();
            accountFilter->addItems(accounts);
            int index = accountFilter->findText(wanted);
            accountFilter->setCurrentIndex(index >= 0 ? index : 0);
        }
        const QString search = searchField->text().trimmed();
        const QString account = accountFilter->currentText();
        for (int i = 0; i < db.logs.size(); ++i) {
            const auto &log = db.logs[i];
            const QString time = log["time"].toString();
            const QString owner = log["account"].toString();
            const QString event = log["event"].toString();
            if (!search.isEmpty() && !time.contains(search, Qt::CaseInsensitive) &&
                !owner.contains(search, Qt::CaseInsensitive) && !event.contains(search, Qt::CaseInsensitive))
                continue;
            if (account != "全部账号" && owner != account) continue;
            logIndexes << i;
            insert({time, owner, event});
        }
    }
    const int count = table->rowCount();
    const QStringList units{"个", "条", "名", "条"};
    if (kind == Logs) {
        const int total = db.logs.size();
        const bool filtering = !searchField->text().trimmed().isEmpty() || accountFilter->currentIndex() > 0;
        countLabel->setText(filtering ? QString("显示 %1 / 共 %2 条").arg(count).arg(total)
                                      : QString("共 %1 条").arg(total));
        emptyTitle->setText(total > 0 ? "没有匹配的日志" : "暂无日志");
    } else {
        countLabel->setText(QString("共 %1 %2").arg(count).arg(units[kind]));
        emptyTitle->setText("暂无" + nouns[kind]);
    }
    content->setCurrentWidget(count ? qobject_cast<QWidget *>(table) : content->widget(1));
    if (count) {
        int row = selected >= 0 ? rowForRecord(selected) : -1;
        table->selectRow(row >= 0 ? row : 0);
    }
    editButton->setEnabled(count > 0);
    removeButton->setEnabled(count > 0);
}

void ManagementPage::removeCurrent() {
    int row = table->currentRow();
    int index = recordIndex(row);
    if (row < 0 || index < 0) return;
    QString name = table->item(row, 0)->text();
    if (kind == Roads) name += " 至 " + table->item(row, 1)->text();
    if (kind == Users) name = table->item(row, 1)->text() + "（" + name + "）";
    QString message;
    if (kind == Logs) {
        QString event = table->item(row, 2)->text();
        if (event.size() > 120) event = event.left(119) + "…";
        message = "确定删除这条日志吗？\n\n时间：" + table->item(row, 0)->text() +
                  "\n账号：" + table->item(row, 1)->text() + "\n操作：" + event;
    } else {
        message = "确定删除" + nouns[kind] + "“" + name + "”吗？";
        if (kind == Regions) {
            int roads = db.graph.adj[index].size();
            if (roads > 0)
                message += QString("\n与该地域相连的 %1 条道路也会删除。").arg(roads);
        }
    }
    if (!confirmDelete(this, message)) return;

    Store data = db;
    auto &graph = data.graph;
    if (kind == Regions) {
        data.positions.removeAt(index);
        graph.regions.erase(graph.regions.begin() + index);
        std::erase_if(graph.roads, [index](Road road) { return road.a == index || road.b == index; });
        for (auto &road : graph.roads) {
            if (road.a > index) --road.a;
            if (road.b > index) --road.b;
        }
    } else if (kind == Roads) {
        graph.roads.erase(graph.roads.begin() + index);
    } else if (kind == Users) {
        data.users.removeAt(index);
    } else {
        data.logs.removeAt(index);
    }
    graph.build();
    if (persist(this, db, data, kind == Logs ? QString() : "删除" + nouns[kind] + " " + name)) {
        refresh();
        emit changed();
    }
}

bool editRecord(QWidget *parent, Store &db, Kind kind, int row) {
    bool create = row < 0;
    QDialog dialog(parent);
    dialog.setWindowTitle((create ? "新增" : "编辑") + nouns[kind]);
    dialog.setMinimumWidth(440);
    auto *outer = new QVBoxLayout(&dialog);
    outer->setContentsMargins(26, 24, 26, 24);
    outer->setSpacing(18);
    auto *form = new QFormLayout;
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    form->setHorizontalSpacing(16);
    form->setVerticalSpacing(13);
    if (kind == Logs) {
        auto *context = Ui::label(db.logs[row]["time"].toString() + " · " + db.logs[row]["account"].toString(),
                                  "muted");
        context->setTextInteractionFlags(Qt::TextSelectableByMouse);
        outer->addWidget(context);
    }
    outer->addLayout(form);

    QList<QWidget *> inputs;
    auto field = [&](const QString &label, const QString &value) {
        auto *input = new QLineEdit(value);
        input->setMaxLength(64);
        input->setAccessibleName(label);
        form->addRow(label, input);
        inputs << input;
        return input;
    };
    auto number = [&](const QString &label, int value, int low, int high = 999999) {
        auto *input = new QSpinBox;
        input->setRange(low, high);
        input->setValue(value);
        input->setAccessibleName(label);
        form->addRow(label, input);
        inputs << input;
        return input;
    };
    auto combo = [&](const QString &label, const QStringList &list, int index) {
        auto *input = new QComboBox;
        input->addItems(list);
        input->setCurrentIndex(index);
        input->setAccessibleName(label);
        form->addRow(label, input);
        inputs << input;
        return input;
    };

    Store data = db;
    auto &graph = data.graph;
    std::function<QString()> apply;
    QString item;
    if (kind == Regions) {
        auto *name = field("地名", create ? QString() : db.name(row));
        auto *supply = number("补给（份）", create ? 0 : graph.regions[row].supply, 0);
        apply = [&, name, supply]() -> QString {
            item = name->text().trimmed();
            if (item.isEmpty()) return "请输入地名。";
            for (int i = 0; i < int(graph.regions.size()); ++i)
                if (i != row && db.name(i) == item) return "该地名已存在。";
            Region region{item.toStdString(), supply->value()};
            if (create) {
                graph.regions.push_back(region);
                double best = -1;
                QPointF location;
                for (int x = 90; x <= 850; x += 55) {
                    for (int y = 80; y <= 560; y += 45) {
                        double distance = 1000;
                        for (auto point : data.positions)
                            distance = qMin(distance, QLineF(point, QPointF(x, y)).length());
                        if (distance > best) {
                            best = distance;
                            location = {double(x), double(y)};
                        }
                    }
                }
                data.positions.append(location);
            } else {
                graph.regions[row] = region;
            }
            return {};
        };
    } else if (kind == Roads) {
        QStringList names;
        for (int i = 0; i < data.positions.size(); ++i)
            names << db.name(i);
        if (names.size() < 2) {
            QMessageBox::information(parent, "新增道路", "请先添加至少两个地域。");
            return false;
        }
        auto road = create ? Road{0, 1, 1, 0} : graph.roads[row];
        auto *a = combo("地域一", names, road.a), *b = combo("地域二", names, road.b);
        auto *length = number("里程（里）", road.length, 1), *risk = number("危险值", road.risk, 0);
        apply = [&, a, b, length, risk]() -> QString {
            Road value{a->currentIndex(), b->currentIndex(), length->value(), risk->value()};
            if (value.a == value.b) return "道路两端必须选择不同地域。";
            for (int i = 0; i < int(graph.roads.size()); ++i) {
                auto old = graph.roads[i];
                if (i != row && std::minmax(old.a, old.b) == std::minmax(value.a, value.b))
                    return "这两个地域之间已有道路。";
            }
            item = a->currentText() + " 至 " + b->currentText();
            if (create)
                graph.roads.push_back(value);
            else
                graph.roads[row] = value;
            return {};
        };
    } else if (kind == Users) {
        auto user = create ? QJsonObject() : data.users[row];
        auto *id = field("账号", user["id"].toString());
        auto *password = field("密码", {});
        password->setEchoMode(QLineEdit::Password);
        if (!create) password->setPlaceholderText("留空则保留原密码");
        auto *reveal = new QCheckBox("显示密码");
        QLineEdit *confirm = nullptr;
        if (create) {
            confirm = field("确认密码", {});
            confirm->setEchoMode(QLineEdit::Password);
        }
        form->addRow(reveal);
        QObject::connect(reveal, &QCheckBox::toggled, &dialog, [password, confirm](bool on) {
            const auto mode = on ? QLineEdit::Normal : QLineEdit::Password;
            password->setEchoMode(mode);
            if (confirm) confirm->setEchoMode(mode);
        });
        auto *name = field("姓名", user["name"].toString());
        QStringList options{"男", "女", "未填写"};
        auto *gender = combo("性别", options, create ? 2 : options.indexOf(user["gender"].toString()));
        auto *age = number("年龄", user["age"].toInt(20), 1, 150);
        auto *home = field("籍贯", user["home"].toString());
        apply = [&, id, password, confirm, name, gender, age, home, user]() mutable -> QString {
            item = id->text().trimmed();
            if (item.isEmpty()) return "请输入账号。";
            if (create) {
                if (password->text().isEmpty()) return "请输入密码。";
                if (confirm->text().isEmpty()) return "请再次输入密码。";
                if (password->text() != confirm->text()) return "两次输入的密码不一致。";
            }
            if (name->text().trimmed().isEmpty()) return "请输入姓名。";
            if (home->text().trimmed().isEmpty()) return "请输入籍贯。";
            for (int i = 0; i < data.users.size(); ++i)
                if ((create || i != row) && data.users[i]["id"] == item) return "该账号已存在。";
            user["id"] = item;
            user["name"] = name->text().trimmed();
            user["home"] = home->text().trimmed();
            user["age"] = age->value();
            user["gender"] = gender->currentText();
            if (!password->text().isEmpty()) Store::setPassword(user, password->text());
            if (create)
                data.users.append(user);
            else
                data.users[row] = user;
            return {};
        };
    } else {
        auto *event = field("操作记录", data.logs[row]["event"].toString());
        event->setMaxLength(1024);
        apply = [&, event]() -> QString {
            if (event->text().trimmed().isEmpty()) return "请输入操作记录。";
            data.logs[row]["event"] = event->text().trimmed();
            return {};
        };
    }

    auto *error = Ui::label("", "error");
    error->setWordWrap(true);
    outer->addWidget(error);
    for (QWidget *input : inputs) {
        if (auto *edit = qobject_cast<QLineEdit *>(input))
            QObject::connect(edit, &QLineEdit::textChanged, &dialog, [error] { error->clear(); });
        else if (auto *spin = qobject_cast<QSpinBox *>(input))
            QObject::connect(spin, QOverload<int>::of(&QSpinBox::valueChanged), &dialog,
                             [error](int) { error->clear(); });
        else if (auto *comboBox = qobject_cast<QComboBox *>(input))
            QObject::connect(comboBox, QOverload<int>::of(&QComboBox::currentIndexChanged), &dialog,
                             [error](int) { error->clear(); });
    }
    auto *actions = new QHBoxLayout;
    actions->addStretch();
    auto *cancel = Ui::button("取消"), *ok = Ui::button("保存", "primary");
    ok->setDefault(true);
    actions->addWidget(cancel);
    actions->addWidget(ok);
    outer->addLayout(actions);
    QObject::connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
    QObject::connect(ok, &QPushButton::clicked, &dialog, [&] {
        data = db;
        auto reason = apply();
        if (!reason.isEmpty()) {
            error->setText(reason);
            return;
        }
        data.graph.build();
        if (persist(&dialog, db, data,
                    kind == Logs ? QString() : (create ? "新增" : "编辑") + nouns[kind] + " " + item))
            dialog.accept();
    });
    return dialog.exec() == QDialog::Accepted;
}
