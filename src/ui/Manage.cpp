#include "Window.h"

static const QStringList nouns{"地域", "道路", "研究员", "日志"};
static const QList<QStringList> headers{{"地名", "补给（份）", "相连道路数"},
                                        {"地域一", "地域二", "里程（里）", "危险值"},
                                        {"账号", "姓名", "性别", "年龄", "籍贯"},
                                        {"时间", "账号", "操作"}};

bool Window::persist(Store data, QString event) {
    auto error = data.save(event);
    if (!error.isEmpty()) {
        QMessageBox::warning(this, "保存失败", error);
        return false;
    }
    db = std::move(data);
    return true;
}

QWidget *Window::manage(Kind kind) {
    auto page = new QWidget;
    auto box = new QVBoxLayout(page);
    box->setContentsMargins(24, 24, 24, 24);
    auto bar = new QHBoxLayout;
    auto title = new QLabel;
    title->setObjectName("title");
    bar->addWidget(title);
    bar->addStretch();
    auto add = button("新增" + nouns[kind], "primary"), change = button("编辑"), remove = button("删除", "danger");
    for (auto b : {change, remove, add})
        bar->addWidget(b);
    add->setVisible(kind != Logs);
    box->addLayout(bar);
    auto table = new QTableWidget(0, headers[kind].size());
    box->addWidget(table);
    table->setHorizontalHeaderLabels(headers[kind]);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->verticalHeader()->hide();
    table->verticalHeader()->setDefaultSectionSize(42);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->setShowGrid(false);
    table->setAlternatingRowColors(true);
    auto refresh = [=, this] {
        int row = table->currentRow();
        table->setRowCount(0);
        auto insert = [&](QStringList values) {
            int n = table->rowCount();
            table->insertRow(n);
            for (int i = 0; i < values.size(); ++i) {
                auto cell = new QTableWidgetItem(values[i]);
                cell->setToolTip(values[i]);
                cell->setTextAlignment(Qt::AlignCenter);
                table->setItem(n, i, cell);
            }
        };
        auto &g = db.graph;
        if (kind == Regions)
            for (int i = 0; i < int(g.regions.size()); ++i)
                insert({db.name(i), QString::number(g.regions[i].supply), QString::number(g.adj[i].size())});
        if (kind == Roads)
            for (auto e : g.roads)
                insert({db.name(e.a), db.name(e.b), QString::number(e.length), QString::number(e.risk)});
        if (kind == Users)
            for (auto u : db.users)
                if (!u["admin"].toBool())
                    insert({u["id"].toString(), u["name"].toString(), u["gender"].toString(),
                            QString::number(u["age"].toInt()), u["home"].toString()});
        if (kind == Logs)
            for (auto l : db.logs)
                insert({l["time"].toString(), l["account"].toString(), l["event"].toString()});
        int n = table->rowCount();
        static const QStringList counts{"%1 个地域", "%1 条道路", "%1 名研究员", "%1 条记录"};
        title->setText(counts[kind].arg(n));
        if (n) table->selectRow(qBound(0, row, n - 1));
        change->setEnabled(n > 0);
        remove->setEnabled(n > 0);
    };
    refresh();
    auto tabs = findChild<QTabWidget *>();
    connect(tabs, &QTabWidget::currentChanged, page, [=] {
        if (tabs->currentWidget() == page) refresh();
    });
    connect(add, &QPushButton::clicked, page, [=, this] {
        if (edit(kind, -1)) refresh();
    });
    connect(change, &QPushButton::clicked, page, [=, this] {
        if (table->currentRow() >= 0 && edit(kind, table->currentRow())) refresh();
    });
    connect(table, &QTableWidget::cellDoubleClicked, change, &QPushButton::click);
    connect(remove, &QPushButton::clicked, page, [=, this] {
        int i = table->currentRow();
        if (i < 0) return;
        QString name = table->item(i, 0)->text();
        if (kind == Roads) name += " — " + table->item(i, 1)->text();
        QString msg = "删除" + nouns[kind] + "「" + name + "」？";
        if (kind == Regions) msg += QString("\n同时删除与之相连的 %1 条道路。").arg(db.graph.adj[i].size());
        if (QMessageBox::question(this, "删除确认", msg, QMessageBox::Yes | QMessageBox::No, QMessageBox::No) !=
            QMessageBox::Yes)
            return;
        auto data = db;
        auto &g = data.graph;
        if (kind == Regions) {
            data.positions.removeAt(i);
            g.regions.erase(g.regions.begin() + i);
            std::erase_if(g.roads, [i](Road e) { return e.a == i || e.b == i; });
            // 顶点数组压缩后，后续下标统一前移。
            for (auto &e : g.roads) {
                if (e.a > i) --e.a;
                if (e.b > i) --e.b;
            }
        } else if (kind == Roads)
            g.roads.erase(g.roads.begin() + i);
        else if (kind == Users)
            data.users.removeAt(i + 1);
        else
            data.logs.removeAt(i);
        g.build();
        if (persist(data, kind == Logs ? QString() : "删除" + nouns[kind] + " " + name)) {
            refresh();
            if (atlas) resetMap();
        }
    });
    return page;
}

bool Window::edit(Kind kind, int row) {
    bool create = row < 0;
    QDialog dialog(this);
    dialog.setWindowTitle((create ? "新增" : "编辑") + nouns[kind]);
    dialog.setMinimumWidth(410);
    auto form = new QFormLayout(&dialog);
    form->setContentsMargins(24, 24, 24, 24);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    auto field = [&](QString label, QString value) {
        auto w = new QLineEdit(value);
        w->setMaxLength(64);
        form->addRow(label, w);
        return w;
    };
    auto number = [&](QString label, int v, int low, int high = 999999) {
        auto w = new QSpinBox;
        w->setRange(low, high);
        w->setValue(v);
        form->addRow(label, w);
        return w;
    };
    auto combo = [&](QString label, QStringList list, int index) {
        auto w = new QComboBox;
        w->addItems(list);
        w->setCurrentIndex(index);
        form->addRow(label, w);
        return w;
    };
    auto data = db;
    auto &g = data.graph;
    std::function<QString()> apply;
    QString item;
    if (kind == Regions) {
        auto name = field("地名", create ? QString() : db.name(row));
        auto supply = number("补给", create ? 0 : g.regions[row].supply, 0);
        apply = [&, name, supply]() -> QString {
            item = name->text().trimmed();
            if (item.isEmpty()) return "请输入地名";
            for (int i = 0; i < int(g.regions.size()); ++i)
                if (i != row && db.name(i) == item) return "地名已存在";
            Region region{item.toStdString(), supply->value()};
            if (create) {
                g.regions.push_back(region);
                // 在较空旷的位置放置新地域。
                double best = -1;
                QPointF location;
                for (int x = 90; x <= 850; x += 55)
                    for (int y = 80; y <= 560; y += 45) {
                        double distance = 1000;
                        for (auto p : data.positions)
                            distance = qMin(distance, QLineF(p, QPointF(x, y)).length());
                        if (distance > best) {
                            best = distance;
                            location = {double(x), double(y)};
                        }
                    }
                data.positions.append(location);
            } else
                g.regions[row] = region;
            return {};
        };
    } else if (kind == Roads) {
        QStringList names;
        for (int i = 0; i < data.positions.size(); ++i)
            names << db.name(i);
        if (names.size() < 2) {
            QMessageBox::information(this, "道路", "请先添加至少两个地域");
            return false;
        }
        auto e = create ? Road{0, 1, 1, 0} : g.roads[row];
        auto a = combo("地域一", names, e.a), b = combo("地域二", names, e.b);
        auto length = number("里程（里）", e.length, 1), risk = number("危险值", e.risk, 0);
        apply = [&, a, b, length, risk]() -> QString {
            Road road{a->currentIndex(), b->currentIndex(), length->value(), risk->value()};
            if (road.a == road.b) return "道路两端请选择不同地域";
            for (int i = 0; i < int(g.roads.size()); ++i) {
                auto old = g.roads[i];
                if (i != row && std::minmax(old.a, old.b) == std::minmax(road.a, road.b)) return "两地已有道路";
            }
            item = a->currentText() + " — " + b->currentText();
            if (create)
                g.roads.push_back(road);
            else
                g.roads[row] = road;
            return {};
        };
    } else if (kind == Users) {
        auto u = create ? QJsonObject() : data.users[row + 1];
        auto id = field("账号", u["id"].toString());
        auto password = field("密码", {});
        password->setEchoMode(QLineEdit::Password);
        if (!create) password->setPlaceholderText("留空保留原密码");
        auto name = field("姓名", u["name"].toString());
        QStringList options{"男", "女", "未填写"};
        auto gender = combo("性别", options, create ? 2 : options.indexOf(u["gender"].toString()));
        auto age = number("年龄", u["age"].toInt(20), 1, 150);
        auto home = field("籍贯", u["home"].toString());
        apply = [&, id, password, name, gender, age, home, u]() mutable -> QString {
            item = id->text().trimmed();
            if (item.isEmpty()) return "请输入账号";
            if (create && password->text().isEmpty()) return "请输入密码";
            if (name->text().trimmed().isEmpty()) return "请输入姓名";
            if (home->text().trimmed().isEmpty()) return "请输入籍贯";
            for (int i = 0; i < data.users.size(); ++i)
                if ((create || i != row + 1) && data.users[i]["id"] == item) return "账号已存在";
            u["id"] = item;
            u["name"] = name->text().trimmed();
            u["home"] = home->text().trimmed();
            u["age"] = age->value();
            u["gender"] = gender->currentText();
            if (!password->text().isEmpty()) Store::setPassword(u, password->text());
            if (create)
                data.users.append(u);
            else
                data.users[row + 1] = u;
            return {};
        };
    } else {
        auto event = field("操作", data.logs[row]["event"].toString());
        event->setMaxLength(1024);
        event->setText(data.logs[row]["event"].toString());
        apply = [&, event]() -> QString {
            if (event->text().trimmed().isEmpty()) return "请输入操作记录";
            data.logs[row]["event"] = event->text().trimmed();
            return {};
        };
    }
    auto error = new QLabel;
    error->setObjectName("error");
    form->addRow(error);
    auto cancel = button("取消"), ok = button("保存", "primary");
    ok->setDefault(true);
    form->addRow(cancel, ok);
    connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
    connect(ok, &QPushButton::clicked, &dialog, [&] {
        auto reason = apply();
        if (!reason.isEmpty()) {
            error->setText(reason);
            return;
        }
        data.graph.build();
        dialog.accept();
    });
    if (!dialog.exec()) return false;
    if (!persist(data, kind == Logs ? QString() : (create ? "新增" : "编辑") + nouns[kind] + " " + item))
        return false;
    if (atlas) resetMap();
    return true;
}
