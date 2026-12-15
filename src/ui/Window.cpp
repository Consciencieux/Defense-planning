#include "Window.h"

static const QStringList modes{"最短距离", "最小危险", "最多补给", "最低建设成本", "最佳选址"};
static const QStringList units{" 里", "", " 份", " 里", " 里"};

Window::Window(Store &store) : db(store) {
    setWindowTitle("大周防务建设规划系统");
    setWindowFlags(Qt::Window);
    resize(db.admin ? 960 : 1280, 780);
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    auto head = new QFrame;
    head->setObjectName("head");
    auto line = new QHBoxLayout(head);
    line->setContentsMargins(10, 0, 18, 0);
    line->addWidget(new QLabel((db.demo ? QString("演示模式    ") : QString()) + (db.admin ? "管理员   " : "研究员   ") + db.account));
    line->addSpacing(12);
    auto logout = button("退出登录", "logout");
    connect(logout, &QPushButton::clicked, this, &QDialog::accept);
    line->addWidget(logout);
    auto tabs = new QTabWidget;
    layout->addWidget(tabs);
    tabs->setCornerWidget(head);
    tabs->setAutoFillBackground(true);
    auto pal = tabs->palette();
    pal.setColor(QPalette::Window, QColor("#153f3c"));
    tabs->setPalette(pal);
    if (db.admin) {
        tabs->addTab(manage(Users), "研究员");
        tabs->addTab(manage(Logs), "使用日志");
    } else {
        tabs->addTab(planning(), "路网规划");
        tabs->addTab(manage(Regions), "地域管理");
        tabs->addTab(manage(Roads), "道路管理");
        connect(tabs, &QTabWidget::currentChanged, this, [this] {
            timer.stop();
            play->setText("播放");
        });
    }
}

QWidget *Window::planning() {
    auto page = new QWidget;
    auto outer = new QVBoxLayout(page);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);
    auto bar = new QHBoxLayout;
    bar->setContentsMargins(24, 18, 24, 18);
    bar->setSpacing(14);
    outer->addLayout(bar);
    mode = new QComboBox;
    mode->addItems(modes);
    mode->setMinimumWidth(164);
    bar->addWidget(new QLabel("规划目标"));
    bar->addWidget(mode);
    auto endpoints = new QWidget;
    auto pair = new QHBoxLayout(endpoints);
    pair->setContentsMargins(10, 0, 0, 0);
    from = new QComboBox;
    to = new QComboBox;
    for (auto combo : {from, to}) {
        combo->setMinimumWidth(112);
        combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        pair->addWidget(new QLabel(combo == from ? "起点" : "终点"));
        pair->addWidget(combo, 1);
    }
    bar->addWidget(endpoints, 2);
    auto rule = new QLabel;
    rule->setObjectName("muted");
    rule->setWordWrap(true);
    bar->addWidget(rule, 1);
    rule->hide();
    solve = button("开始规划", "primary");
    solve->setMinimumWidth(145);
    bar->addWidget(solve);
    auto layout = new QHBoxLayout;
    outer->addLayout(layout, 1);
    layout->setSpacing(0);
    auto left = new QVBoxLayout;
    auto tools = new QHBoxLayout;
    tools->setContentsMargins(22, 10, 18, 10);
    tools->setSpacing(8);
    legend = new QLabel;
    tools->addWidget(legend);
    weights = new QLabel;
    tools->addSpacing(20);
    tools->addWidget(weights);
    tools->addStretch();
    atlas = new Atlas(db);
    auto out = button("−"), in = button("＋"), fit = button("全图");
    for (auto b : {out, in, fit})
        tools->addWidget(b);
    connect(out, &QPushButton::clicked, this, [this] { atlas->zoom(.8); });
    connect(in, &QPushButton::clicked, this, [this] { atlas->zoom(1.25); });
    connect(fit, &QPushButton::clicked, atlas, &Atlas::fit);
    left->addWidget(atlas, 1);
    left->addLayout(tools);
    layout->addLayout(left, 1);
    side = new QWidget;
    side->setFixedWidth(324);
    layout->addWidget(side);
    auto box = new QVBoxLayout(side);
    box->setContentsMargins(22, 8, 22, 18);
    box->setSpacing(14);
    auto candidates = new QLabel("候选地域");
    candidates->setObjectName("section");
    box->addWidget(candidates);
    choices = new QListWidget;
    choices->setSelectionMode(QAbstractItemView::MultiSelection);
    choices->setMinimumHeight(90);
    box->addWidget(choices);
    summary = new QLabel;
    summary->setObjectName("result");
    summary->setWordWrap(true);
    summary->setTextFormat(Qt::PlainText);
    box->addWidget(summary);
    detail = new QLabel;
    detail->setTextFormat(Qt::RichText);
    detail->setWordWrap(true);
    detail->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    detail->setTextInteractionFlags(Qt::TextSelectableByMouse);
    scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(detail);
    box->addWidget(scroll, 1);
    method = new QLabel;
    method->setObjectName("muted");
    box->addWidget(method);
    auto controls = new QHBoxLayout;
    play = button("播放");
    next = button("下一步");
    controls->addWidget(play);
    controls->addWidget(next);
    box->addLayout(controls);
    connect(mode, &QComboBox::currentIndexChanged, this, [=, this] {
        endpoints->setVisible(current() <= Supply);
        choices->setVisible(current() == Site);
        candidates->setVisible(current() == Site);
        static const QStringList rules{"", "", "每地限经一次，含起终点补给", "各路段每里造价相同",
                                       "按到各候选地的总里程选址"};
        rule->setText(rules[current()]);
        rule->setVisible(current() >= Supply);
        pickStart = true;
        clearPlan();
    });
    choices->hide();
    candidates->hide();
    connect(from, &QComboBox::currentIndexChanged, this, &Window::clearPlan);
    connect(to, &QComboBox::currentIndexChanged, this, &Window::clearPlan);
    connect(choices, &QListWidget::itemSelectionChanged, this, &Window::clearPlan);
    atlas->select = [this](int i) {
        if (current() == Site) {
            auto item = choices->item(i);
            item->setSelected(!item->isSelected());
        } else if (current() <= Supply) {
            (pickStart ? from : to)->setCurrentIndex(i);
            pickStart = !pickStart;
            clearPlan();
        }
    };
    atlas->editRegion = [this](int i) { edit(Regions, i); };
    atlas->relocate = [this](int i) { persist(db, "调整位置 " + db.name(i)); };
    connect(solve, &QPushButton::clicked, this, &Window::compute);
    connect(next, &QPushButton::clicked, this, [this] {
        timer.stop();
        play->setText("播放");
        step();
    });
    connect(&timer, &QTimer::timeout, this, &Window::step);
    connect(play, &QPushButton::clicked, this, [this] {
        if (timer.isActive()) {
            timer.stop();
            play->setText("播放");
        } else {
            timer.start(1100);
            play->setText("暂停");
            step();
        }
    });
    resetMap();
    return page;
}
void Window::resetMap() {
    QSignalBlocker a(from), b(to), c(choices);
    from->clear();
    to->clear();
    choices->clear();
    for (int i = 0; i < db.positions.size(); ++i) {
        from->addItem(db.name(i));
        to->addItem(db.name(i));
        choices->addItem(db.name(i));
        if (i < 5) choices->item(i)->setSelected(true);
    }
    to->setCurrentIndex(to->count() - 1);
    pickStart = true;
    clearPlan();
}
void Window::clearPlan() {
    ++generation;
    worker.request_stop();
    timer.stop();
    frame = -1;
    result = {};
    play->setText("播放");
    play->setEnabled(false);
    next->setEnabled(false);
    side->setVisible(current() == Site);
    choices->setMaximumHeight(QWIDGETSIZE_MAX);
    play->hide();
    next->hide();
    method->hide();
    summary->hide();
    detail->clear();
    scroll->hide();
    solve->setText("开始规划");
    atlas->active.clear();
    atlas->chosen.clear();
    atlas->focusNode = -1;
    atlas->showRisk = current() == Risk;
    if (current() <= Supply) atlas->chosen = {from->currentIndex(), to->currentIndex()};
    if (current() == Site)
        for (auto item : choices->selectedItems())
            atlas->chosen << choices->row(item);
    legend->setText(QString("%1 个地域，%2 条道路").arg(db.positions.size()).arg(db.graph.roads.size()));
    weights->setText(atlas->showRisk ? "道路危险值" : "道路里程（里）");
    summary->clear();
    atlas->viewport()->update();
}
void Window::compute() {
    if (solve->text() == "取消计算") {
        clearPlan();
        return;
    }
    clearPlan();
    int a = from->currentIndex(), b = to->currentIndex();
    auto m = current();
    side->show();
    summary->show();
    if (a < 0) {
        summary->setText("请先在地域管理中添加地域");
        return;
    }
    if (m <= Supply && a == b) {
        summary->setText("请选择两个不同的地域");
        return;
    }
    if (m == Site && atlas->chosen.size() < 2) {
        summary->setText("请至少选择两个地域");
        return;
    }
    solve->setText("取消计算");
    summary->setText("计算中…");
    std::vector<int> candidates(atlas->chosen.begin(), atlas->chosen.end());
    std::sort(candidates.begin(), candidates.end());
    // 工作线程只读图快照。切换规划条件后丢弃旧结果。
    worker = std::jthread([this, id = generation, g = db.graph, m, a, b, candidates](std::stop_token token) {
        auto answer = plan(g, m, a, b, candidates, token);
        QMetaObject::invokeMethod(
            this,
            [this, id, answer = std::move(answer)]() mutable {
                if (id != generation) return;
                solve->setText("开始规划");
                result = std::move(answer);
                detail->clear();
                if (result.vertex < 0) {
                    summary->setText(current() == Network ? "路网未连通，请在道路管理中补充连接道路"
                                                          : "所选地域之间没有通路");
                    return;
                }
                choices->setMaximumHeight(128);
                method->setVisible(!result.steps.empty());
                play->setVisible(!result.steps.empty());
                next->setVisible(!result.steps.empty());
                scroll->show();
                play->setEnabled(!result.steps.empty());
                next->setEnabled(play->isEnabled());
                render(-1);
                QString event = summary->text();
                if (current() <= Supply) event = from->currentText() + " → " + to->currentText() + "  " + event;
                if (current() == Network) event = "道路建设  " + event;
                if (current() == Site) event = "最佳选址  " + event;
                persist(db, event);
            },
            Qt::QueuedConnection);
    });
}
void Window::step() {
    if (frame + 1 >= int(result.steps.size())) {
        timer.stop();
        play->setText("播放");
        render(-1);
    } else
        render(frame + 1);
}
void Window::render(int index) {
    frame = index;
    auto m = current();
    bool final = index < 0;
    Step s = final ? Step{result.vertex, result.value, result.edges} : result.steps[index];
    atlas->active = s.edges;
    atlas->focusNode = m == Network ? -1 : s.vertex;
    if (m == Site) atlas->chosen.clear();
    atlas->viewport()->update();
    static const QStringList names{"Dijkstra", "Dijkstra", "回溯搜索", "Kruskal", "Floyd"};
    method->setText(names[m] + (final
                                    ? " 算法回放"
                                    : QString("    第 %1 步，共 %2 步").arg(index + 1).arg(result.steps.size())));
    static const QStringList keys{"里程", "危险值", "补给", "总里程", "距离总和"};
    QString heading = keys[m];
    if (m == Site) heading = db.name(s.vertex) + "  " + heading;
    summary->setText(heading + "  " + QString::number(s.value) + units[m]);
    QStringList rows;
    auto row = [&](QString name, QString value) {
        rows << QString("<tr><td>%1</td><td align='right'>%2</td></tr>")
                    .arg(name.toHtmlEscaped(), value.toHtmlEscaped());
    };
    QString route;
    if (m <= Supply) {
        int u = from->currentIndex();
        long long length = 0, risk = 0, supply = db.graph.regions[u].supply;
        QStringList path{db.name(u)};
        for (int i : s.edges) {
            auto e = db.graph.roads[i];
            u = e.a == u ? e.b : e.a;
            path << db.name(u);
            length += e.length;
            risk += e.risk;
            supply += db.graph.regions[u].supply;
        }
        route = "<p>" + path.join(" → ").toHtmlEscaped() + "</p>";
        if (m != Distance) row("里程", QString::number(length) + " 里");
        if (m != Risk) row("危险值", QString::number(risk));
        if (m != Supply) row("补给", QString::number(supply) + " 份");
    } else if (m == Network) {
        for (auto i : s.edges) {
            auto e = db.graph.roads[i];
            row(db.name(e.a) + " 至 " + db.name(e.b), QString::number(e.length) + " 里");
        }
    } else {
        for (auto &item : result.steps) {
            if (item.vertex == s.vertex) {
                if (!final) break;
                continue;
            }
            row(db.name(item.vertex), QString::number(item.value) + " 里");
        }
    }
    detail->setText(route + "<table width='100%' cellspacing='0' cellpadding='5'>" + rows.join("") + "</table>");
    scroll->verticalScrollBar()->setValue(0);
}
