#include "Planning.h"
#include "Workspace.h"
#include <iterator>

namespace {
const QString objectives[]{"最短里程", "最低危险", "最多补给", "建设总里程", "距离总和"};
const QString units[]{" 里", "", " 份", " 里", " 里"};
const QString methods[]{"Dijkstra", "Dijkstra", "回溯搜索", "Kruskal", "Floyd"};
struct Totals {
    long long length = 0, risk = 0, supply = 0;
};
Totals totals(const Graph &g, int node, const Array<int> &edges) {
    Totals t;
    t.supply = g.regions[node].supply;
    for (int e : edges) {
        auto road = g.roads[e];
        node = road.a == node ? road.b : road.a;
        t.length += road.length;
        t.risk += road.risk;
        t.supply += g.regions[node].supply;
    }
    return t;
}

class EndpointRail : public QWidget {
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        auto &c = UiTheme::instance().palette();
        p.setPen(QPen(c.borderStrong, 2, Qt::DotLine));
        p.drawLine(9, 27, 9, height() - 27);
        p.setPen(QPen(c.startMarker, 3));
        p.drawEllipse(QPointF(9, 18), 4, 4);
        p.setBrush(c.endMarker);
        p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(9, height() - 19), 5, 5);
        const QPointF arrow[]{{5., height() - 16.}, {13., height() - 16.}, {9., height() - 10.}};
        p.drawPolygon(arrow, 3);
    }
};
} // namespace

PlanningPage::PlanningPage(Store &store, QButtonGroup *tasks, QVBoxLayout *side, QWidget *parent)
    : QWidget(parent), db(store), railLayout(side), taskGroup(tasks) {
    buildMap();
    buildSide(side);
    connect(tasks, &QButtonGroup::idToggled, this, [this](int id, bool checked) {
        if (!checked) return;
        cancelConnection();
        refresh(id == 1);
    });
    connect(from, &QComboBox::currentIndexChanged, this, &PlanningPage::routeInputsChanged);
    connect(to, &QComboBox::currentIndexChanged, this, &PlanningPage::routeInputsChanged);
    resetMap();
}

void PlanningPage::buildMap() {
    atlas = new Atlas(db, this);
    atlas->setOverlayMargins({359, 46, 26, 40});
    auto bar = [&](QWidget *&widget, bool vertical = false) {
        widget = new QFrame(this);
        widget->setObjectName("mapBar");
        auto *box = new QBoxLayout(vertical ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight, widget);
        box->setContentsMargins(4, 4, 4, 4);
        box->setSpacing(0);
        return box;
    };
    auto *layers = bar(tools);
    layers->setSpacing(4);
    buildSearch(layers);
    bindEditing();
    auto *display = Ui::button("路网", "iconButton");
    display->setObjectName("mapDisplay");
    display->setFixedSize(108, 30);
    display->setAccessibleName("地图图层");
    Ui::glyph(display, "layers");
    auto *menu = new QMenu(display);
    auto *layersGroup = new QActionGroup(menu);
    const QString labels[]{"路网", "里程", "危险值", "补给"};
    for (int i = 0; i < std::size(labels); ++i) {
        auto *action = menu->addAction(labels[i]);
        layersGroup->addAction(action);
        action->setCheckable(true);
        action->setChecked(i == 0);
        connect(action, &QAction::triggered, this, [this, display, action, i] {
            display->setText(action->text());
            atlas->layer = i;
            atlas->viewport()->update();
        });
    }
    display->setMenu(menu);
    layers->addWidget(display);
    buildZoom(bar(zoomBar, true));
    auto *hint = bar(hintCard);
    mapHint = Ui::label();
    mapHint->setMargin(6);
    hint->addWidget(mapHint);
    auto *cancelRoad = Ui::button("取消", "textButton");
    hint->addWidget(cancelRoad);
    connect(cancelRoad, &QPushButton::clicked, this, &PlanningPage::cancelConnection);
    hintCard->hide();
    connect(atlas, &Atlas::select, this, &PlanningPage::selectRegion);
    connect(atlas, &Atlas::selectRoad, this, [this](int edge) {
        if (toggle->isChecked()) return;
        atlas->locateRoad(edge, task() != 0);
    });
}

void PlanningPage::buildSearch(QBoxLayout *layers) {
    mapSearch = new QLineEdit;
    mapSearch->setObjectName("mapSearch");
    mapSearch->setAccessibleName("搜索地域或道路");
    mapSearch->setPlaceholderText("搜索地域或道路");
    mapSearch->setFixedSize(184, 30);
    mapSearch->setClearButtonEnabled(true);
    searchModel = new QStandardItemModel(mapSearch);
    auto *completer = new QCompleter(searchModel, mapSearch);
    completer->setCaseSensitivity(Qt::CaseInsensitive);
    completer->setFilterMode(Qt::MatchContains);
    completer->setCompletionRole(Qt::UserRole + 2);
    completer->setMaxVisibleItems(6);
    completer->popup()->setObjectName("mapSearchResults");
    mapSearch->setCompleter(completer);
    connect(completer, qOverload<const QModelIndex &>(&QCompleter::activated), this,
            [this](const QModelIndex &result) {
                const int index = result.data(Qt::UserRole).toInt();
                const bool road = result.data(Qt::UserRole + 1).toBool();
                mapSearch->clear();
                atlas->setFocus();
                atlas->preview = atlas->selectedRoad = -1;
                if (road) {
                    if (index < 0 || index >= int(db.graph.roads.size())) return;
                    atlas->locateRoad(index, task() != 0 && !atlas->hasPlan());
                } else {
                    atlas->locate(index);
                    if (!atlas->hasPlan() && atlas->startNode < 0 && atlas->endNode < 0 && atlas->chosen.empty())
                        atlas->preview = index;
                    atlas->viewport()->update();
                }
            });
    layers->addWidget(mapSearch);
    Ui::focusSearch(this, mapSearch);
}

void PlanningPage::buildZoom(QBoxLayout *zoom) {
    auto control = [&](QString name, QString label) {
        auto *b = Ui::button("", "iconButton");
        b->setAccessibleName(label);
        b->setToolTip(label);
        b->setIconSize(QSize(19, 19));
        b->setFixedSize(32, 33);
        Ui::glyph(b, name);
        zoom->addWidget(b);
        return b;
    };
    auto *zoomIn = control("plus", "放大");
    auto *zoomOut = control("minus", "缩小");
    zoom->addWidget(Ui::hairline());
    auto *fit = control("fit", "全图");
    connect(fit, &QPushButton::clicked, atlas, &Atlas::fit);
    connect(zoomIn, &QPushButton::clicked, this, [this] { atlas->zoom(1.25); });
    connect(zoomOut, &QPushButton::clicked, this, [this] { atlas->zoom(.8); });
    connect(atlas, &Atlas::viewChanged, this, [this, zoomIn, zoomOut] {
        zoomIn->setEnabled(!atlas->atMaximumZoom());
        zoomOut->setEnabled(!atlas->atMinimumZoom());
    });
}

void PlanningPage::selectRegion(int index) {
    if (atlas->source >= 0) return finishRoad(index);
    if (toggle->isChecked()) return;
    if (task() == 2) {
        candidates[index] = !candidates[index];
        refresh(false);
    } else if (task() == 1 && atlas->disconnected.contains(index)) {
        connectFrom(index);
    } else {
        atlas->preview = index;
        atlas->viewport()->update();
        auto *menu = new QMenu(this);
        menu->setAttribute(Qt::WA_DeleteOnClose);
        auto *start = menu->addAction("设为起点");
        menu->addAction("设为终点");
        connect(menu, &QMenu::triggered, this, [this, index, start](QAction *action) {
            taskGroup->button(0)->click();
            (action == start ? from : to)->setCurrentIndex(index);
        });
        connect(menu, &QMenu::aboutToHide, this, [this] {
            atlas->preview = -1;
            atlas->viewport()->update();
        });
        menu->popup(atlas->viewport()->mapToGlobal(atlas->mapFromScene(db.positions[index])));
    }
}

void PlanningPage::resizeEvent(QResizeEvent *) {
    const bool compact = height() < 720;
    railLayout->setSpacing(compact ? 5 : 10);
    atlas->setGeometry(rect());
    for (auto *bar : {tools, zoomBar, hintCard})
        bar->adjustSize();
    tools->move(width() - tools->width() - 18, 18);
    zoomBar->move(width() - zoomBar->width() - 18, height() - zoomBar->height() - 18);
    hintCard->move(370, 18);
}

void PlanningPage::buildSide(QVBoxLayout *side) {
    buildRouteInputs(side);
    emptyAction = Ui::button("新增地域", "primary");
    connect(emptyAction, &QPushButton::clicked, this, [this] {
        if (editRegion(-1, Atlas::layoutBounds().center())) resetMap();
    });
    side->addWidget(emptyAction);
    message = Ui::label("", "error");
    message->setWordWrap(true);
    side->addWidget(message);
    title = Ui::label("", "sectionTitle");
    title->setTextFormat(Qt::PlainText);
    title->setWordWrap(true);
    summary = Ui::label("", "muted");
    summary->setContentsMargins(5, 0, 4, 0);
    summary->setWordWrap(true);
    side->addWidget(title);
    side->addWidget(summary);
    backToBest = Ui::button("返回推荐", "textButton");
    backToBest->hide();
    connect(backToBest, &QPushButton::clicked, this, [this] { render(-1); });
    side->addWidget(backToBest, 0, Qt::AlignLeft);
    buildPlayback(side);
}

void PlanningPage::buildRouteInputs(QVBoxLayout *side) {
    inputs = new QWidget;
    auto *group = new QVBoxLayout(inputs);
    group->setContentsMargins(0, 0, 0, 0);
    group->setSpacing(11);
    auto *endpoints = new QFrame;
    endpoints->setObjectName("endpoints");
    auto *fields = new QHBoxLayout(endpoints);
    fields->setContentsMargins(9, 3, 5, 3);
    fields->setSpacing(5);
    auto *rail = new EndpointRail;
    rail->setFixedWidth(18);
    fields->addWidget(rail);
    auto *rows = new QGridLayout;
    rows->setSpacing(0);
    from = new QComboBox;
    to = new QComboBox;
    for (int i = 0; i < 2; ++i) {
        auto *combo = i ? to : from;
        QString label = i ? "终点" : "起点";
        auto *name = Ui::label(label, "fieldLabel");
        name->setBuddy(combo);
        combo->setObjectName("place");
        combo->setAccessibleName(label);
        combo->setPlaceholderText("选择" + label);
        combo->setFixedHeight(36);
        combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        rows->addWidget(name, 2 * i, 0);
        rows->addWidget(combo, 2 * i, 1);
    }
    rows->setColumnStretch(1, 1);
    rows->addWidget(Ui::hairline(), 1, 0, 1, 2);
    fields->addLayout(rows, 1);
    auto *swap = Ui::button("", "iconButton");
    swap->setAccessibleName("交换起终点");
    swap->setToolTip("交换起终点");
    Ui::glyph(swap, "swap");
    swap->setFixedSize(30, 30);
    fields->addWidget(swap);
    connect(swap, &QPushButton::clicked, this, [this] {
        QSignalBlocker a(from), b(to);
        int start = from->currentIndex();
        from->setCurrentIndex(to->currentIndex());
        to->setCurrentIndex(start);
        routeInputsChanged();
    });
    group->addWidget(endpoints);
    auto *routes = new QFrame;
    routes->setObjectName("routeSelector");
    auto *segments = new QHBoxLayout(routes);
    segments->setSpacing(2);
    segments->setContentsMargins(3, 3, 3, 3);
    auto *conditions = new QButtonGroup(routes);
    for (int i = 0; i < 3; ++i) {
        auto *button = option[i] = Ui::button(objectives[i], "route");
        button->setFixedHeight(29);
        button->setCheckable(true);
        conditions->addButton(button, i);
        segments->addWidget(button, 1);
    }
    connect(conditions, &QButtonGroup::idClicked, this, [this](int id) { selectRoute(Mode(id)); });
    group->addWidget(routes);
    metrics = new QWidget;
    auto *numbers = new QGridLayout(metrics);
    numbers->setContentsMargins(0, 3, 0, 3);
    const QString labels[]{"里程", "危险值", "补给"};
    for (int i = 0; i < 3; ++i) {
        numbers->addWidget(Ui::label(labels[i], "muted"), 0, i, Qt::AlignCenter);
        value[i] = Ui::label("", "optionValue");
        numbers->addWidget(value[i], 1, i, Qt::AlignCenter);
        numbers->setColumnStretch(i, 1);
    }
    group->addWidget(metrics);
    cancelSearch = Ui::button("取消计算", "textButton");
    connect(cancelSearch, &QPushButton::clicked, this, &PlanningPage::cancelAction);
    group->addWidget(cancelSearch);
    side->addWidget(inputs);
}

void PlanningPage::buildPlayback(QVBoxLayout *side) {
    player = new QWidget;
    auto *playback = new QGridLayout(player);
    playback->setContentsMargins(0, 0, 0, 0);
    method = Ui::label("", "muted");
    playback->addWidget(method, 0, 0, 1, 2);
    scrubber = new QSlider(Qt::Horizontal);
    scrubber->setAccessibleName("计算步骤");
    playback->addWidget(scrubber, 1, 0, 1, 2);
    play = Ui::button("回放", "primary");
    auto *next = Ui::button("单步执行");
    playback->addWidget(play, 2, 0);
    playback->addWidget(next, 2, 1);
    side->addWidget(player);
    toggle = Ui::button("计算过程", "textButton");
    toggle->setCheckable(true);
    Ui::glyph(toggle, "play");
    side->addWidget(toggle, 0, Qt::AlignLeft);
    connect(toggle, &QPushButton::toggled, this, [this](bool on) {
        pause();
        toggle->setText(on ? "返回方案" : "计算过程");
        player->setVisible(on);
        inputs->setVisible(!on && currentMode() <= Supply && !db.positions.empty());
        render(on ? 0 : -1);
    });
    connect(scrubber, &QSlider::valueChanged, this, [this](int frame) {
        pause();
        render(frame);
    });
    connect(next, &QPushButton::clicked, this, [this] {
        pause();
        step();
    });
    connect(&timer, &QTimer::timeout, this, &PlanningPage::step);
    connect(play, &QPushButton::clicked, this, [this] {
        if (timer.isActive())
            pause();
        else {
            if (scrubber->value() == scrubber->maximum()) render(0);
            timer.start(1050);
            play->setText("暂停");
        }
    });
}

void PlanningPage::pause() {
    timer.stop();
    play->setText("回放");
}

void PlanningPage::step() {
    if (scrubber->value() >= scrubber->maximum())
        toggle->setChecked(false);
    else
        render(scrubber->value() + 1);
}

// 切换任务或修改输入时，先退出旧回放并取消旧搜索，再计算当前方案。
void PlanningPage::refresh(bool record) {
    worker.request_stop();
    busy = false;
    pause();
    QSignalBlocker block(toggle);
    toggle->setChecked(false);
    toggle->setText("计算过程");
    player->hide();
    atlas->disconnected.clear();
    const Mode mode = currentMode();
    bool empty = db.positions.empty();
    emptyAction->setVisible(empty);
    inputs->setVisible(!empty && task() == 0);
    atlas->startNode = task() == 0 ? from->currentIndex() : -1;
    atlas->endNode = task() == 0 ? to->currentIndex() : -1;
    atlas->chosen.clear();
    message->hide();
    if (empty) return render(-1);

    QString error;
    if (mode == Site) {
        for (int i = 0; i < candidates.size(); ++i)
            if (candidates[i]) atlas->chosen.push_back(i);
        answers[Site] = {};
        if (atlas->chosen.size() >= 2) {
            answers[Site] = plan(db.graph, Site, 0, 0, atlas->chosen);
            if (answers[Site].vertex < 0) error = "候选地域之间不可达，请检查道路连接。";
        }
    } else if (mode == Network) {
        answers[Network] = plan(db.graph, Network, 0, 0, {}, db.demo);
        atlas->disconnected = std::move(answers[Network].disconnected);
        if (answers[Network].vertex < 0) error = "路网未连通，点选红色地域添加道路。";
    } else if (atlas->startNode < 0 || atlas->endNode < 0) {
        clearRoutes();
        render(-1);
        return;
    } else if (atlas->startNode == atlas->endNode) {
        error = "起点和终点必须是两个不同的地域。";
    } else if (answers[mode].vertex < 0) {
        if (mode == Supply) return startSupply();
        answers[mode] = plan(db.graph, mode, atlas->startNode, atlas->endNode, {}, db.demo);
    }
    showResult(error, record);
}

void PlanningPage::showResult(QString error, bool record) {
    const auto mode = currentMode();
    const bool valid = answers[mode].vertex >= 0;
    if (!valid && error.isEmpty() && mode <= Supply)
        error = "起点和终点之间没有可达路径。";
    message->setText(error);
    message->setVisible(!error.isEmpty());
    render(-1);
    if (record && valid) logResult();
}

void PlanningPage::selectRoute(Mode desired) {
    if (desired == routeMode) return;
    if (desired == Supply) previousRoute = routeMode;
    routeMode = desired;
    refresh(true);
}

void PlanningPage::startSupply() {
    busy = true;
    render(-1);
    // 搜索只读路网副本。切换条件后，即使旧结果已排队，也要丢弃。
    worker = std::jthread([this, graph = db.graph, replay = db.demo, start = atlas->startNode, end = atlas->endNode](std::stop_token stop) {
        Result result = plan(graph, Supply, start, end, {}, replay, stop);
        QMetaObject::invokeMethod(this, [this, stop, result = std::move(result)]() mutable {
            if (stop.stop_requested()) return;
            busy = false;
            answers[Supply] = std::move(result);
            showResult({}, true); }, Qt::QueuedConnection);
    });
}

// 负数表示最终方案，其余下标对应算法记录的回放步骤。
void PlanningPage::render(int frame) {
    const Mode mode = currentMode();
    auto &result = answers[mode];
    const auto &frames = mode == Site ? result.sites : result.steps;
    const bool valid = result.vertex >= 0, final = frame < 0;
    backToBest->hide();
    metrics->setVisible(valid && mode <= Supply && final);
    cancelSearch->setVisible(busy);
    if (mode <= Supply) option[mode]->setChecked(true);
    title->setVisible(valid && (!final || mode > Supply));
    summary->setVisible(mode == Site && !db.positions.empty() && (valid || atlas->chosen.size() < 2));
    toggle->setVisible(db.demo && valid && !frames.empty());
    if (!valid) {
        atlas->showPlan({});
        if (mode == Site) summary->setText("在地图上选择至少两个候选地。");
        return;
    }
    const auto &edges = final ? result.edges : frames[frame].edges;
    const int vertex = final ? result.vertex : frames[frame].vertex;
    const auto cost = final ? result.value : frames[frame].value;
    Array<int> winners;
    if (mode == Site) {
        for (const auto &site : result.sites)
            if (final ? site.value == cost : site.vertex == vertex) winners.push_back(site.vertex);
    }
    const bool tied = winners.size() > 1;
    atlas->showPlan(edges, !final && mode <= Supply ? vertex : -1, std::move(winners));
    if (!final) {
        QSignalBlocker block(scrubber);
        scrubber->setRange(0, int(frames.size()) - 1);
        scrubber->setValue(frame);
        method->setText(QString("%1（第 %2 步，共 %3 步）")
                            .arg(methods[mode])
                            .arg(frame + 1)
                            .arg(frames.size()));
    }
    if (mode <= Supply) {
        auto t = totals(db.graph, atlas->startNode, edges);
        value[0]->setText(QString::number(t.length) + " 里");
        value[1]->setText(QString::number(t.risk));
        value[2]->setText(QString::number(t.supply) + " 份");
        if (!final) title->setText(db.name(vertex) + "   " + QString::number(cost) + units[mode]);
    } else if (mode == Network) {
        title->setText((final ? "连通全境最少需修路" : "已选道路总长") + QString(" %1 里").arg(cost));
    } else {
        title->setText(final ? (tied ? "并列推荐营址" : "推荐营址") : "候选营址");
        summary->setText(QString("到其余候选地的总距离为 %1 里").arg(cost));
    }
}

void PlanningPage::logResult() {
    const Mode mode = currentMode();
    const auto &result = answers[mode];
    QString event = objectives[mode] + " " + QString::number(result.value) + units[mode];
    if (mode <= Supply) event = from->currentText() + " → " + to->currentText() + "  " + event;
    if (auto error = db.save(event); !error.isEmpty()) QMessageBox::warning(this, "保存失败", error);
}

void PlanningPage::resetMap(int removed) {
    cancelConnection();
    refreshSearch();
    moves.clear();
    cursor = 0;
    for (auto &answer : answers) answer = {};
    const bool initial = from->count() == 0;
    if (removed >= 0) candidates.removeAt(removed);
    while (candidates.size() < db.positions.size())
        candidates.push_back(initial && db.demo && candidates.size() < 5);
    for (auto *combo : {from, to}) {
        const QSignalBlocker block(combo);
        int index = combo->currentIndex();
        if (removed >= 0 && index >= removed) index = index == removed ? -1 : index - 1;
        combo->clear();
        for (int i = 0; i < db.positions.size(); ++i) combo->addItem(db.name(i));
        if (initial && db.demo) index = combo == from ? 0 : combo->count() - 1;
        combo->setCurrentIndex(index);
    }
    refresh(false);
}

void PlanningPage::clearRoutes() {
    answers[Distance] = answers[Risk] = answers[Supply] = {};
}

void PlanningPage::routeInputsChanged() {
    clearRoutes();
    cancelConnection();
    refresh(true);
}

void PlanningPage::cancelAction() {
    if (connecting())
        cancelConnection();
    else if (toggle->isChecked())
        toggle->setChecked(false);
    else if (busy) {
        routeMode = previousRoute;
        refresh(false);
    } else if (mapSearch->hasFocus() && !mapSearch->text().isEmpty()) {
        mapSearch->clear();
        atlas->setFocus();
    } else if (atlas->selectedRoad >= 0 || atlas->preview >= 0) {
        atlas->selectedRoad = atlas->preview = -1;
        atlas->viewport()->update();
    } else if (task() == 2)
        render(-1);
}

void PlanningPage::refreshSearch() {
    searchModel->clear();
    auto add = [this](const QString &name, int index, bool road, const QString &keywords) {
        auto *item = new QStandardItem(name);
        item->setData(index, Qt::UserRole);
        item->setData(road, Qt::UserRole + 1);
        item->setData(keywords, Qt::UserRole + 2);
        searchModel->appendRow(item);
    };
    for (int i = 0; i < db.positions.size(); ++i) {
        const QString name = db.name(i);
        add(name, i, false, name);
    }
    for (int i = 0; i < int(db.graph.roads.size()); ++i) {
        const auto &edge = db.graph.roads[i];
        const QString a = db.name(edge.a), b = db.name(edge.b);
        add(db.roadName(edge), i, true, a + "至" + b + " " + b + "至" + a + " " + a + " " + b + " " + b + " " + a);
    }
}

void PlanningPage::compareSite(int node) {
    for (const auto &entry : answers[Site].sites) {
        if (entry.vertex != node) continue;
        atlas->showPlan(entry.edges, -1, Array<int>(1, node));
        title->setText("候选营址");
        summary->setText(QString("到其余候选地的总距离为 %1 里").arg(entry.value));
        backToBest->show();
        return;
    }
}
