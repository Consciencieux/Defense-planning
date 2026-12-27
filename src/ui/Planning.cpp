#include "Manage.h"
#include "Planning.h"
#include "Workspace.h"
#include <algorithm>

namespace {
const QStringList objectives{"最短里程", "最低危险", "最多补给", "建设总里程", "距离总和"};
const QStringList units{" 里", "", " 份", " 里", " 里"};
const QStringList methods{"Dijkstra", "Dijkstra", "回溯搜索", "Kruskal", "Floyd"};
struct Totals {
    long long length = 0, risk = 0, supply = 0;
};
Totals totals(const Graph &g, int node, const std::vector<int> &edges) {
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
        p.drawPolygon(QPolygonF{{5., height() - 16.}, {13., height() - 16.}, {9., height() - 10.}});
    }
};
} // namespace

PlanningPage::PlanningPage(Store &store, QButtonGroup *tasks, QVBoxLayout *side, QWidget *parent)
    : QWidget(parent), db(store), railLayout(side), taskGroup(tasks) {
    buildMap();
    buildSide(side);
    lastTask = task();
    connect(tasks, &QButtonGroup::idClicked, this, [this](int id) {
        if (id == lastTask) return;
        lastTask = id;
        cancelConnection();
        refresh(false);
        if (id == 1 && answers[Network].vertex >= 0) logResult();
    });
    auto changed = [this] {
        clearRoutes();
        cancelConnection();
        refresh(true);
    };
    connect(from, &QComboBox::currentIndexChanged, this, changed);
    connect(to, &QComboBox::currentIndexChanged, this, changed);
    resetMap();
}

void PlanningPage::buildMap() {
    atlas = new Atlas(db, this);
    atlas->setOverlayMargins({359, 46, 26, 40});
    auto bar = [&](QWidget *&widget, bool vertical = false) {
        widget = new QFrame(this);
        widget->setObjectName("mapBar");
        Ui::elevate(widget, 14);
        auto *box = new QBoxLayout(vertical ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight, widget);
        box->setContentsMargins(4, 4, 4, 4);
        box->setSpacing(0);
        return box;
    };
    auto *layers = bar(tools);
    layers->setSpacing(4);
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
            atlas->locateRoad(index);
            if (task() == 0 || !atlas->active.empty()) {
                atlas->selectedRoad = -1;
                atlas->viewport()->update();
            }
        } else {
            atlas->locate(index);
            if (atlas->active.empty() && atlas->startNode < 0 && atlas->endNode < 0 && atlas->chosen.empty())
                atlas->preview = index;
            atlas->viewport()->update();
        }
    });
    layers->addWidget(mapSearch);
    connect(new QShortcut(QKeySequence::Find, this), &QShortcut::activated, this, [this] {
        mapSearch->setFocus();
        mapSearch->selectAll();
    });
    auto *undo = moves.createUndoAction(this);
    undo->setShortcut(QKeySequence::Undo);
    addAction(undo);
    auto *redo = moves.createRedoAction(this);
    redo->setShortcut(QKeySequence::Redo);
    addAction(redo);

    auto *display = Ui::button("路网", "iconButton");
    display->setObjectName("mapDisplay");
    display->setFixedSize(108, 30);
    display->setAccessibleName("地图图层");
    Ui::glyph(display, Ui::LineIcon::Layers);
    auto *menu = new QMenu(display);
    auto *layersGroup = new QActionGroup(menu);
    const QStringList labels{"路网", "里程", "危险值", "补给"};
    for (int i = 0; i < labels.size(); ++i) {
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
    auto *zoom = bar(zoomBar, true);
    auto control = [&](Ui::LineIcon name, QString label) {
        auto *b = Ui::button("", "iconButton");
        b->setAccessibleName(label);
        b->setToolTip(label);
        b->setIconSize(QSize(19, 19));
        b->setFixedSize(32, 33);
        Ui::glyph(b, name);
        zoom->addWidget(b);
        return b;
    };
    zoomIn = control(Ui::LineIcon::Plus, "放大");
    zoomOut = control(Ui::LineIcon::Minus, "缩小");
    zoom->addWidget(Ui::hairline());
    auto *fit = control(Ui::LineIcon::Fit, "全图");
    connect(fit, &QPushButton::clicked, atlas, &Atlas::fit);
    connect(zoomIn, &QPushButton::clicked, this, [this] { atlas->zoom(1.25); });
    connect(zoomOut, &QPushButton::clicked, this, [this] { atlas->zoom(.8); });
    atlas->viewChanged = [this] {
        zoomIn->setEnabled(!atlas->atMaximumZoom());
        zoomOut->setEnabled(!atlas->atMinimumZoom());
    };
    auto *hint = bar(hintCard);
    mapHint = Ui::label();
    mapHint->setMargin(6);
    hint->addWidget(mapHint);
    cancelRoad = Ui::button("取消", "textButton");
    hint->addWidget(cancelRoad);
    connect(cancelRoad, &QPushButton::clicked, this, &PlanningPage::cancelConnection);
    hintCard->hide();
    atlas->select = [this](int index) {
        if (atlas->source >= 0) {
            int source = atlas->source;
            if (source == index) {
                setMapHint("请选择另一个地域");
                return;
            }
            for (auto road : db.graph.roads) {
                if (std::minmax(road.a, road.b) == std::minmax(source, index)) {
                    setMapHint("两地已有道路，请选择其他地域");
                    return;
                }
            }
            cancelConnection();
            if (editRecord(this, db, Roads, -1, {}, source, index)) resetMap();
            return;
        }
        if (toggle->isChecked()) return;
        if (task() == 2) {
            if (!candidates.remove(index)) candidates.insert(index);
            refresh(false);
        } else if (task() == 1 && atlas->disconnected.contains(index)) {
            connectFrom(index);
        } else {
            atlas->preview = index;
            atlas->viewport()->update();
            auto *menu = new QMenu(this);
            menu->setAttribute(Qt::WA_DeleteOnClose);
            menu->addSection(db.name(index));
            auto endpoint = [this, index](QComboBox *field) {
                taskGroup->button(0)->click();
                field->setCurrentIndex(index);
            };
            menu->addAction("设为起点", this, [this, endpoint] { endpoint(from); });
            menu->addAction("设为终点", this, [this, endpoint] { endpoint(to); });
            connect(menu, &QMenu::aboutToHide, this, [this] {
                atlas->preview = -1;
                atlas->viewport()->update();
            });
            menu->popup(atlas->viewport()->mapToGlobal(atlas->mapFromScene(db.positions[index])));
        }
    };
    atlas->selectRoad = [this](int edge) {
        if (toggle->isChecked()) return;
        atlas->locateRoad(edge);
        if (task() == 0) atlas->selectedRoad = -1;
    };
    atlas->place = [this](QPointF point) { placeAt(point); };
    atlas->context = [this](int node, int road, QPointF point, QPoint global) {
        mapMenu(node, road, point, global);
    };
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

void PlanningPage::setMapHint(const QString &text) {
    mapHint->setText(text);
    mapHint->setVisible(!text.isEmpty());
    hintCard->setVisible(connecting());
    hintCard->adjustSize();
}

void PlanningPage::buildSide(QVBoxLayout *side) {
    inputs = new QWidget;
    auto *group = new QVBoxLayout(inputs);
    group->setContentsMargins(0, 0, 0, 0);
    group->setSpacing(11);
    endpoints = new QFrame;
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
    to->setPlaceholderText("选择终点");
    for (int i = 0; i < 2; ++i) {
        auto *combo = i ? to : from;
        QString label = i ? "终点" : "起点";
        auto *name = Ui::label(label, "fieldLabel");
        name->setBuddy(combo);
        combo->setObjectName("place");
        combo->setAccessibleName(label);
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
    Ui::glyph(swap, Ui::LineIcon::Swap);
    swap->setFixedSize(30, 30);
    fields->addWidget(swap);
    connect(swap, &QPushButton::clicked, this, [this] {
        QSignalBlocker a(from), b(to);
        int start = from->currentIndex();
        from->setCurrentIndex(to->currentIndex());
        to->setCurrentIndex(start);
        clearRoutes();
        cancelConnection();
        refresh(true);
    });
    group->addWidget(endpoints);
    routes = new QFrame;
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
    const QStringList labels{"里程", "危险值", "补给"};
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
    emptyAction = Ui::button("新增地域", "primary");
    connect(emptyAction, &QPushButton::clicked, this, [this] {
        if (editRecord(this, db, Regions, -1, QPointF(460, 305))) resetMap();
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
    player = new QWidget;
    auto *playback = new QGridLayout(player);
    playback->setContentsMargins(0, 0, 0, 0);
    method = Ui::label("", "muted");
    playback->addWidget(method, 0, 0, 1, 2);
    scrubber = new QSlider(Qt::Horizontal);
    scrubber->setAccessibleName("计算步骤");
    playback->addWidget(scrubber, 1, 0, 1, 2);
    play = Ui::button("回放", "primary");
    next = Ui::button("单步执行");
    playback->addWidget(play, 2, 0);
    playback->addWidget(next, 2, 1);
    side->addWidget(player);
    toggle = Ui::button("计算过程", "textButton");
    toggle->setCheckable(true);
    Ui::glyph(toggle, Ui::LineIcon::Play);
    side->addWidget(toggle, 0, Qt::AlignLeft);
    connect(toggle, &QPushButton::toggled, this, [this](bool on) {
        pause();
        toggle->setText(on ? "返回方案" : "计算过程");
        player->setVisible(on);
        inputs->setVisible(!on && mode <= Supply && !db.positions.empty());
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

void PlanningPage::refresh(bool record) {
    ++generation;
    worker.request_stop();
    busy = false;
    pause();
    QSignalBlocker block(toggle);
    toggle->setChecked(false);
    toggle->setText("计算过程");
    player->hide();
    atlas->selectedRoad = -1;
    atlas->disconnected.clear();
    atlas->winners.clear();
    backToBest->hide();
    mode = task() == 1 ? Network : task() == 2 ? Site : routeMode;
    bool empty = db.positions.empty();
    emptyAction->setVisible(empty);
    inputs->setVisible(!empty && task() == 0);
    atlas->startNode = task() == 0 ? from->currentIndex() : -1;
    atlas->endNode = task() == 0 ? to->currentIndex() : -1;
    atlas->chosen.clear();
    atlas->preview = -1;
    QString error;
    if (empty) {
        message->hide();
        routes->hide();
        render(-1);
        return;
    }
    if (mode == Site) {
        std::vector<int> ids;
        for (int i = 0; i < db.positions.size(); ++i)
            if (candidates.contains(i)) {
                ids.push_back(i);
                atlas->chosen << i;
            }
        answers[Site] = {};
        if (ids.size() >= 2) {
            answers[Site] = plan(db.graph, Site, 0, 0, ids);
            if (answers[Site].vertex < 0) error = "候选地域之间不可达，请检查道路连接。";
        }
    } else if (mode == Network) {
        answers[Network] = plan(db.graph, Network, 0, 0);
        if (answers[Network].vertex < 0) error = "路网未连通，点选红色地域添加道路。";
    } else if (atlas->startNode < 0 || atlas->endNode < 0) {
        clearRoutes();
    } else if (atlas->startNode == atlas->endNode)
        error = "起点和终点必须是两个不同的地域。";
    else if (mode != Supply) {
        if (answers[mode].vertex < 0)
            answers[mode] = plan(db.graph, mode, atlas->startNode, atlas->endNode);
        if (answers[mode].vertex < 0) error = "起点和终点之间没有可达路径。";
    }
    message->setText(error);
    message->setVisible(!error.isEmpty());
    routes->setVisible(true);
    if (mode == Supply && error.isEmpty() && atlas->startNode >= 0 && atlas->endNode >= 0 &&
        answers[Supply].vertex < 0) {
        startSupply();
        return;
    }
    render(-1);
    if (mode == Network && answers[Network].vertex < 0) showComponents();
    if (record && answers[mode].vertex >= 0) logResult();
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
    worker = std::jthread([this, id = ++generation, graph = db.graph, a = atlas->startNode,
                           b = atlas->endNode](std::stop_token stop) {
        auto result = plan(graph, Supply, a, b, {}, stop);
        QMetaObject::invokeMethod(
            this,
            [this, id, result = std::move(result)]() mutable {
                if (id != generation) return;
                busy = false;
                answers[Supply] = std::move(result);
                render(-1);
                if (answers[Supply].vertex >= 0) logResult();
                else {
                    message->setText("起点和终点之间没有可达路径。");
                    message->show();
                }
            },
            Qt::QueuedConnection);
    });
}

void PlanningPage::render(int frame) {
    auto &result = answers[mode];
    const bool valid = result.vertex >= 0, final = frame < 0;
    atlas->active.clear();
    atlas->focusNode = atlas->preview = atlas->selectedRoad = -1;
    atlas->winners.clear();
    atlas->viewport()->update();
    backToBest->hide();
    metrics->setVisible(valid && mode <= Supply && final);
    cancelSearch->setVisible(busy);
    if (mode <= Supply) option[mode]->setChecked(true);
    title->setVisible(valid && (!final || mode > Supply));
    summary->setVisible(mode == Site && !db.positions.empty() && (valid || candidates.size() < 2));
    toggle->setVisible(db.demo && valid && !result.steps.empty());
    if (!valid) {
        if (mode == Site) summary->setText("在地图上选择至少两个候选地。");
        return;
    }
    const Step step = final ? Step{result.vertex, result.value, result.edges} : result.steps[frame];
    atlas->active = step.edges;
    if (mode == Site) {
        if (final) {
            for (const auto &entry : result.steps)
                if (entry.value == result.value) atlas->winners << entry.vertex;
            if (atlas->winners.size() > 1) atlas->active.clear();
        } else atlas->winners << step.vertex;
    } else if (!final && mode != Network) atlas->focusNode = step.vertex;
    if (!final) {
        QSignalBlocker block(scrubber);
        scrubber->setRange(0, int(result.steps.size()) - 1);
        scrubber->setValue(frame);
        method->setText(QString("%1（第 %2 步，共 %3 步）")
                            .arg(methods[mode]).arg(frame + 1).arg(result.steps.size()));
    }
    if (mode <= Supply) {
        auto t = totals(db.graph, atlas->startNode, step.edges);
        value[0]->setText(QString::number(t.length) + " 里");
        value[1]->setText(QString::number(t.risk));
        value[2]->setText(QString::number(t.supply) + " 份");
        if (!final) title->setText(db.name(step.vertex) + "   " + QString::number(step.value) + units[mode]);
    } else if (mode == Network) {
        title->setText((final ? "连通全境最少需修路" : "已选道路总长") + QString(" %1 里").arg(step.value));
    } else {
        title->setText(final ? (atlas->winners.size() > 1 ? "并列推荐营址" : "推荐营址") : "候选营址");
        summary->setText(QString("到其余候选地的总距离为 %1 里").arg(step.value));
    }
}

void PlanningPage::logResult() {
    const auto &result = answers[mode];
    QString event = objectives[mode] + " " + QString::number(result.value) + units[mode];
    if (mode <= Supply) event = from->currentText() + " → " + to->currentText() + "  " + event;
    if (auto error = db.save(event); !error.isEmpty()) QMessageBox::warning(this, "保存失败", error);
}

void PlanningPage::cancelConnection() {
    moving = -1;
    atlas->placing = false;
    atlas->viewport()->unsetCursor();
    atlas->source = -1;
    cancelRoad->hide();
    setMapHint("");
    atlas->viewport()->update();
}

void PlanningPage::mapMenu(int node, int road, QPointF point, QPoint global) {
    if (toggle->isChecked()) return;
    if (connecting()) {
        cancelConnection();
        return;
    }
    QMenu menu(this);
    if (task() == 2 && candidates.contains(node) && answers[Site].vertex >= 0) {
        menu.addAction("查看此处设营方案", this, [this, node] { compareSite(node); });
        menu.addSeparator();
    }
    if (node < 0 && road < 0) {
        auto *add = menu.addAction("新增地域");
        if (menu.exec(global) != add) return;
        placeAt(point);
        return;
    }
    Kind kind = node >= 0 ? Regions : Roads;
    int index = node >= 0 ? node : road;
    QAction *link = nullptr;
    if (node >= 0) {
        link = menu.addAction("新增道路");
        link->setEnabled(db.graph.adj[node].size() + 1 < db.graph.regions.size());
    }
    auto *edit = menu.addAction(node >= 0 ? "编辑地域" : "编辑道路");
    auto *remove = menu.addAction(node >= 0 ? "删除地域" : "删除道路");
    auto *move = node >= 0 ? menu.addAction("移动地域") : nullptr;
    auto *action = menu.exec(global);
    if (!action) return;
    if (action == move) beginPlace(node);
    else if (action == link) {
        connectFrom(node);
    } else if (action == edit) {
        if (editRecord(this, db, kind, index)) resetMap();
    } else if (action == remove && removeMapRecord(this, db, kind, index)) {
        resetMap(node);
    }
}

void PlanningPage::resetMap(int removed) {
    cancelConnection();
    refreshSearch();
    moves.clear();
    clearRoutes();
    answers[Site] = answers[Network] = {};
    auto previous = [removed](int i) { return i + (removed >= 0 && i >= removed); };
    int start = from->currentIndex(), end = to->currentIndex();
    auto selected = candidates;
    candidates.clear();
    int oldCount = from->count();
    QSignalBlocker a(from), b(to);
    from->clear();
    to->clear();
    from->setPlaceholderText("选择起点");
    from->setCurrentIndex(-1);
    to->setCurrentIndex(-1);
    for (int i = 0; i < db.positions.size(); ++i) {
        from->addItem(db.name(i));
        to->addItem(db.name(i));
        int old = previous(i);
        if (old == start) from->setCurrentIndex(i);
        if (old == end) to->setCurrentIndex(i);
        if (oldCount ? selected.contains(old) : db.demo && i < 5) candidates.insert(i);
    }
    if (db.demo && !oldCount) {
        from->setCurrentIndex(0);
        to->setCurrentIndex(to->count() - 1);
    }
    refresh(false);
}

void PlanningPage::clearRoutes() {
    answers[Distance] = answers[Risk] = answers[Supply] = {};
}

void PlanningPage::cancelAction() {
    if (connecting()) cancelConnection();
    else if (toggle->isChecked()) toggle->setChecked(false);
    else if (busy) {
        routeMode = previousRoute;
        refresh(false);
    } else if (mapSearch->hasFocus() && !mapSearch->text().isEmpty()) {
        mapSearch->clear();
        atlas->setFocus();
    } else if (atlas->selectedRoad >= 0 || atlas->preview >= 0) {
        atlas->selectedRoad = atlas->preview = -1;
        atlas->viewport()->update();
    } else if (mode == Site && task() == 2) render(-1);
}

void PlanningPage::connectFrom(int node) {
    cancelConnection();
    atlas->source = node;
    cancelRoad->show();
    setMapHint("");
    atlas->viewport()->update();
}

void PlanningPage::beginPlace(int node) {
    cancelConnection();
    moving = node;
    atlas->placing = true;
    atlas->viewport()->setCursor(Qt::CrossCursor);
    cancelRoad->show();
    setMapHint(node >= 0 ? "选择新位置" : "在地图上选点");
}

namespace {
class MoveRegion : public QUndoCommand {
    Store &db;
    Atlas *atlas;
    int node;
    QPointF before, after;
    void apply(QPointF target) {
        Store data = db;
        data.positions[node] = target;
        auto error = data.save("移动地域 " + db.name(node));
        if (!error.isEmpty()) {
            setObsolete(true);
            QMessageBox::warning(atlas, "保存失败", error);
            return;
        }
        db = std::move(data);
        atlas->viewport()->update();
    }
  public:
    MoveRegion(Store &store, Atlas *map, int index, QPointF point)
        : db(store), atlas(map), node(index), before(store.positions[index]), after(point) {}
    void undo() override { apply(before); }
    void redo() override { apply(after); }
};
}

void PlanningPage::placeAt(QPointF point) {
    QPointF location(qBound(46., point.x(), 874.), qBound(28., point.y(), 582.));
    for (int i = 0; i < db.positions.size(); ++i) {
        auto delta = db.positions[i] - location;
        if (i != moving && qAbs(delta.x()) < 88 && qAbs(delta.y()) < 52) {
            QToolTip::showText(atlas->viewport()->mapToGlobal(atlas->mapFromScene(point)),
                               "离已有地域太近，请换个位置", atlas);
            return;
        }
    }
    int node = moving;
    cancelConnection();
    if (node >= 0) {
        if (location != db.positions[node]) moves.push(new MoveRegion(db, atlas, node, location));
    } else if (editRecord(this, db, Regions, -1, location)) {
        resetMap();
    }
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
        add(a + " 至 " + b, i, true, a + "至" + b + " " + b + "至" + a + " " + a + " " + b + " " + b + " " + a);
    }
}

void PlanningPage::showComponents() {
    QSet<int> visited;
    QList<QList<int>> groups;
    for (int i = 0; i < db.positions.size(); ++i) {
        if (visited.contains(i)) continue;
        QList<int> nodes{i};
        visited.insert(i);
        for (int k = 0; k < nodes.size(); ++k)
            for (auto arc : db.graph.adj[nodes[k]])
                if (!visited.contains(arc.to)) {
                    visited.insert(arc.to);
                    nodes << arc.to;
                }
        groups.append(nodes);
    }
    std::stable_sort(groups.begin(), groups.end(), [](auto &a, auto &b) { return a.size() > b.size(); });
    for (int i = 1; i < groups.size(); ++i)
        for (int node : groups[i]) {
            atlas->disconnected << node;
        }
    atlas->viewport()->update();
}

void PlanningPage::compareSite(int node) {
    for (const auto &entry : answers[Site].steps) {
        if (entry.vertex != node) continue;
        atlas->winners = {node};
        atlas->active = entry.edges;
        atlas->selectedRoad = -1;
        title->setText("候选营址");
        summary->setText(QString("到其余候选地的总距离为 %1 里").arg(entry.value));
        backToBest->show();
        atlas->viewport()->update();
        return;
    }
}
