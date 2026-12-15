#include "Window.h"

static const QStringList modes{"最短距离", "最小危险", "最多补给", "最低建设成本", "最佳选址"};
static const QStringList methods{"Dijkstra  ·  累计里程最短", "Dijkstra  ·  累计危险值最小",
                                 "回溯剪枝  ·  含首尾，每地只计一次", "Kruskal  ·  按里程计费，连通全境",
                                 "Floyd  ·  到所选各地的距离总和最小"};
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
    line->setContentsMargins(24, 13, 20, 13);
    auto brand = new QLabel("大周   /   防务建设规划");
    brand->setObjectName("brand");
    line->addWidget(brand);
    line->addStretch();
    line->addWidget(new QLabel((db.admin ? "管理员   " : "研究员   ") + db.account));
    line->addSpacing(12);
    auto logout = button("退出登录", "logout");
    connect(logout, &QPushButton::clicked, this, &QDialog::accept);
    line->addWidget(logout);
    layout->addWidget(head);
    auto tabs = new QTabWidget;
    layout->addWidget(tabs);
    if (db.admin) {
        tabs->addTab(manage(Users), "研究员");
        tabs->addTab(manage(Logs), "使用日志");
    } else {
        tabs->addTab(planning(), "智慧规划");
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
    auto layout = new QHBoxLayout(page);
    layout->setSpacing(0);
    layout->setContentsMargins(0, 0, 0, 0);
    auto left = new QVBoxLayout;
    auto tools = new QHBoxLayout;
    tools->setContentsMargins(18, 10, 12, 10);
    legend = new QLabel;
    tools->addWidget(legend);
    tools->addStretch();
    atlas = new Atlas(db);
    auto out = button("−"), in = button("＋"), fit = button("全图");
    for (auto b : {out, in, fit})
        tools->addWidget(b);
    connect(out, &QPushButton::clicked, this, [this] { atlas->zoom(.8); });
    connect(in, &QPushButton::clicked, this, [this] { atlas->zoom(1.25); });
    connect(fit, &QPushButton::clicked, atlas, &Atlas::fit);
    left->addLayout(tools);
    left->addWidget(atlas, 1);
    layout->addLayout(left, 1);
    auto side = new QWidget;
    side->setObjectName("side");
    side->setFixedWidth(316);
    layout->addWidget(side);
    auto box = new QVBoxLayout(side);
    box->setContentsMargins(22, 20, 22, 20);
    box->setSpacing(11);
    auto title = new QLabel("智慧规划");
    title->setObjectName("title");
    box->addWidget(title);
    mode = new QComboBox;
    mode->addItems(modes);
    box->addWidget(mode);
    method = new QLabel;
    method->setObjectName("muted");
    method->setWordWrap(true);
    box->addWidget(method);
    auto endpoints = new QWidget;
    auto form = new QFormLayout(endpoints);
    form->setContentsMargins(0, 0, 0, 0);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    from = new QComboBox;
    to = new QComboBox;
    form->addRow("起点", from);
    form->addRow("终点", to);
    form->addRow(new QLabel("在地图上依次点击起点和终点"));
    box->addWidget(endpoints);
    choices = new QListWidget;
    choices->setSelectionMode(QAbstractItemView::MultiSelection);
    choices->setMaximumHeight(160);
    choices->setMinimumHeight(80);
    box->addWidget(choices);
    solve = button("开始规划", "primary");
    box->addWidget(solve);
    summary = new QLabel;
    summary->setObjectName("result");
    summary->setWordWrap(true);
    summary->setTextFormat(Qt::PlainText);
    box->addWidget(summary);
    detail = new QLabel;
    detail->setTextFormat(Qt::PlainText);
    detail->setWordWrap(true);
    detail->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    detail->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(detail);
    box->addWidget(scroll, 1);
    auto controls = new QHBoxLayout;
    play = button("播放");
    next = button("下一步");
    controls->addWidget(play);
    controls->addWidget(next);
    box->addLayout(controls);
    connect(mode, &QComboBox::currentIndexChanged, this, [=, this] {
        endpoints->setVisible(current() <= Supply);
        choices->setVisible(current() == Site);
        pickStart = true;
        clearPlan();
    });
    choices->hide();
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
            summary->setText(db.name(i) + QString("  ·  补给 %1").arg(db.graph.regions[i].supply));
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
    solve->setText("开始规划");
    atlas->active.clear();
    atlas->chosen.clear();
    atlas->focusNode = -1;
    atlas->showRisk = current() == Risk;
    if (current() <= Supply) atlas->chosen = {from->currentIndex(), to->currentIndex()};
    if (current() == Site)
        for (auto item : choices->selectedItems())
            atlas->chosen << choices->row(item);
    legend->setText(QString("全境舆图    %1 地域  ·  %2 道路    /    %3")
                        .arg(db.positions.size())
                        .arg(db.graph.roads.size())
                        .arg(atlas->showRisk ? "危险值" : "里程（里）"));
    method->setText(methods[current()]);
    summary->clear();
    detail->setText(current() == Site ? "点击地图或列表选取候选地域。" : "");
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
    if (a < 0 || (m <= Supply && a == b)) {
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
                    summary->setText(current() == Network ? "全境尚未连通" : "所选地域之间没有通路");
                    return;
                }
                play->setEnabled(!result.steps.empty());
                next->setEnabled(play->isEnabled());
                render(-1);
                QString event = summary->text();
                if (current() <= Supply) event = from->currentText() + " → " + to->currentText() + "  " + event;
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
    QString heading = m == Site ? db.name(s.vertex) : modes[m];
    if (!final) {
        heading = QString("%1 / %2    ").arg(index + 1).arg(result.steps.size());
        heading += m == Network ? "已修建" : m == Supply ? "当前最多" : db.name(s.vertex);
    }
    summary->setText(heading + "   " + QString::number(s.value) + units[m]);
    QStringList rows;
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
        rows << path.join(" → ") << ""
             << QString("里程 %1 里   ·   危险 %2   ·   补给 %3").arg(length).arg(risk).arg(supply);
    } else if (m == Network) {
        for (int i : s.edges) {
            auto e = db.graph.roads[i];
            rows << QString("%1 — %2     %3 里").arg(db.name(e.a), db.name(e.b)).arg(e.length);
        }
    } else {
        rows << "各候选地的距离总和";
        for (auto &item : result.steps) {
            rows << QString("%1    %2 里").arg(db.name(item.vertex)).arg(item.value);
            if (!final && item.vertex == s.vertex) break;
        }
    }
    detail->setText(rows.join("\n"));
}
