#include "Planning.h"
#include "Workspace.h"

namespace {
const QString units[]{" 里", "", " 份", " 里", " 里"};
const QString methods[]{"Dijkstra", "Dijkstra", "回溯搜索", "Kruskal"};
Array<int> bestSites(const Result &result) {
    Array<int> winners;
    for (const auto &site : result.sites)
        if (site.value == result.value) winners.push_back(site.vertex);
    return winners;
}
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

} // namespace

PlanningPage::PlanningPage(Store &store, QWidget *parent)
    : QWidget(parent), db(store), map(new PlanningMap(store, this)), atlas(map->view()), panel(new PlanningPanel(this)) {
    auto *layout = new QGridLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(map, 0, 0);
    auto *inset = new QVBoxLayout;
    inset->setContentsMargins(16, 16, 16, 18);
    inset->setSpacing(12);
    inset->addWidget(panel, 0, Qt::AlignLeft | Qt::AlignTop);
    inset->addStretch();
    layout->addLayout(inset, 0, 0);
    panel->raise();

    connect(panel, &PlanningPanel::taskChanged, this, [this](PlanningTask selected) {
        cancelConnection();
        map->follow(currentMode());
        refresh(selected == PlanningTask::Roads);
    });
    connect(panel, &PlanningPanel::endpointsChanged, this, &PlanningPage::routeInputsChanged);
    connect(panel, &PlanningPanel::routeChanged, this, &PlanningPage::selectRoute);
    connect(panel, &PlanningPanel::addRegionRequested, this, [this] {
        if (editRegion(-1, Atlas::layoutBounds().center())) resetMap();
    });
    connect(panel, &PlanningPanel::cancelRequested, this, &PlanningPage::cancelAction);
    connect(panel, &PlanningPanel::playbackToggled, this, [this](bool open) {
        pause();
        render(open ? 0 : -1);
    });
    connect(panel, &PlanningPanel::frameRequested, this, [this](int frame) {
        pause();
        render(frame);
    });
    connect(panel, &PlanningPanel::stepRequested, this, [this] {
        pause();
        step();
    });
    connect(panel, &PlanningPanel::playRequested, this, [this] {
        if (timer.isActive()) pause();
        else {
            if (panel->lastFrame()) render(0);
            timer.start(1050);
            panel->setPlaying(true);
        }
    });
    connect(&timer, &QTimer::timeout, this, &PlanningPage::step);
    connect(map, &PlanningMap::searchSelected, this, &PlanningPage::locateSearchResult);
    connect(map, &PlanningMap::cancelRequested, this, &PlanningPage::cancelConnection);
    connect(atlas, &Atlas::select, this, &PlanningPage::selectRegion);
    connect(atlas, &Atlas::selectRoad, this, [this](int edge) {
        if (!panel->playbackOpen()) atlas->locateRoad(edge, task() != PlanningTask::Routes);
    });
    bindEditing();
    resetMap();
}

void PlanningPage::resizeEvent(QResizeEvent *) {
    panel->setCompact(height() < 720);
}

void PlanningPage::locateSearchResult(int index, bool road) {
    atlas->preview = atlas->selectedRoad = -1;
    if (road) {
        if (index < 0 || index >= db.graph.roads.size()) return;
        atlas->locateRoad(index, task() != PlanningTask::Routes && !atlas->hasPlan());
    } else {
        atlas->locate(index);
        if (!atlas->hasPlan() && atlas->startNode < 0 && atlas->endNode < 0 && atlas->chosen.empty())
            atlas->preview = index;
        atlas->viewport()->update();
    }
}

void PlanningPage::selectRegion(int index) {
    if (atlas->source >= 0) return finishRoad(index);
    if (panel->playbackOpen()) return;
    if (task() == PlanningTask::Sites) {
        candidates[index] = !candidates[index];
        answers[Site] = {};
        refresh(true);
    } else if (task() == PlanningTask::Roads && atlas->disconnected.contains(index)) {
        connectFrom(index);
    } else {
        atlas->preview = index;
        atlas->viewport()->update();
        auto *menu = new QMenu(this);
        menu->setAttribute(Qt::WA_DeleteOnClose);
        auto *start = menu->addAction("设为起点");
        menu->addAction("设为终点");
        connect(menu, &QMenu::triggered, this, [this, index, start](QAction *action) {
            if (task() != PlanningTask::Routes) panel->openRoutes();
            panel->setEndpoint(action == start, index);
        });
        connect(menu, &QMenu::aboutToHide, this, [this] {
            atlas->preview = -1;
            atlas->viewport()->update();
        });
        menu->popup(atlas->viewport()->mapToGlobal(atlas->mapFromScene(db.positions[index])));
    }
}

void PlanningPage::pause() {
    timer.stop();
    panel->setPlaying(false);
}

void PlanningPage::step() {
    if (panel->lastFrame())
        panel->setPlaybackOpen(false);
    else
        render(panel->frameIndex() + 1);
}

// 切换任务或修改输入时，先退出旧回放并取消旧搜索，再计算当前方案。
void PlanningPage::refresh(bool record) {
    worker.request_stop();
    busy = false;
    pause();
    panel->resetPlayback();
    atlas->disconnected.clear();
    const Mode mode = currentMode();
    bool empty = db.positions.empty();
    atlas->startNode = task() == PlanningTask::Routes ? panel->startIndex() : -1;
    atlas->endNode = task() == PlanningTask::Routes ? panel->endIndex() : -1;
    atlas->chosen.clear();
    panel->showError({});
    if (empty) return render(-1);

    QString error;
    if (mode == Site) {
        for (int i = 0; i < candidates.size(); ++i)
            if (candidates[i]) atlas->chosen.push_back(i);
        if (atlas->chosen.size() >= 2 && answers[Site].vertex < 0) {
            answers[Site] = plan(db.graph, Site, 0, 0, atlas->chosen);
            if (answers[Site].vertex < 0) error = "候选地之间不可达，请检查道路连接。";
        }
    } else if (mode == Network) {
        if (answers[Network].vertex >= 0) {
            record = false;
        } else {
            answers[Network] = plan(db.graph, Network, 0, 0, {}, db.demo);
            atlas->disconnected = answers[Network].disconnected;
        }
        if (answers[Network].vertex < 0) error = "路网未连通，点选红色地域添加道路。";
    } else if (atlas->startNode < 0 || atlas->endNode < 0) {
        clearRoutes();
        render(-1);
        return;
    } else if (atlas->startNode == atlas->endNode) {
        error = "起点和终点不能相同。";
    } else if (answers[mode].vertex < 0) {
        if (mode == Supply) return startSupply(record);
        answers[mode] = plan(db.graph, mode, atlas->startNode, atlas->endNode, {}, db.demo);
    }
    showResult(error, record);
}

void PlanningPage::showResult(QString error, bool record) {
    const auto mode = currentMode();
    const bool valid = answers[mode].vertex >= 0;
    if (!valid && error.isEmpty() && mode <= Supply)
        error = "起点与终点不连通。";
    panel->showError(error);
    render(-1);
    if (record && valid) logResult();
}

void PlanningPage::selectRoute(Mode desired) {
    if (desired == routeMode) {
        map->follow(currentMode());
        return;
    }
    if (desired == Supply) previousRoute = routeMode;
    routeMode = desired;
    map->follow(currentMode());
    refresh(true);
}

void PlanningPage::startSupply(bool record) {
    busy = true;
    render(-1);
    // 搜索只读路网副本。切换条件后，即使旧结果已排队，也要丢弃。
    worker = std::jthread([this, record, graph = db.graph, replay = db.demo, start = atlas->startNode, end = atlas->endNode](std::stop_token stop) {
        Result result = plan(graph, Supply, start, end, {}, replay, stop);
        QMetaObject::invokeMethod(this, [this, stop, record, result = std::move(result)]() mutable {
            if (stop.stop_requested()) return;
            busy = false;
            answers[Supply] = std::move(result);
            showResult({}, record); }, Qt::QueuedConnection);
    });
}

QString PlanningPage::siteNames(const Array<int> &sites) const {
    QStringList names;
    for (int node : sites) names << db.name(node);
    return names.join("、");
}

// 负数表示最终结果；选址逐项比较候选方案，其余任务展示计算步骤。
void PlanningPage::render(int frame) {
    const Mode mode = currentMode();
    auto &result = answers[mode];
    const auto &frames = mode == Site ? result.sites : result.steps;
    const bool valid = result.vertex >= 0, final = frame < 0;
    panel->clearResult();
    const bool comparing = mode == Site;
    panel->showView(mode, db.positions.empty(), busy, valid && !frames.empty() && (db.demo || comparing), timer.isActive());
    if (!valid) {
        atlas->showPlan({});
        if (busy) {
            panel->showNotice("正在计算…");
        } else if (mode == Site && !db.positions.empty() && atlas->chosen.size() < 2) {
            panel->showNotice(atlas->chosen.empty() ? "在地图上选择至少两个候选地。" : "再选择一个候选地。");
        }
        return;
    }
    const auto &edges = final ? result.edges : frames[frame].edges;
    const int vertex = final ? result.vertex : frames[frame].vertex;
    const auto cost = final ? result.value : frames[frame].value;
    Array<int> winners;
    if (comparing) winners = final ? bestSites(result) : Array<int>(1, vertex);
    const QString names = comparing ? siteNames(winners) : QString();
    const bool tied = winners.size() > 1;
    atlas->showPlan(edges, !final && mode <= Supply ? vertex : -1, std::move(winners));
    if (!final) {
        panel->showFrame(frame, frames.size(), comparing
            ? QString("方案 %1 / %2").arg(frame + 1).arg(frames.size())
            : QString("%1（第 %2 步，共 %3 步）").arg(methods[mode]).arg(frame + 1).arg(frames.size()));
    }
    if (mode <= Supply) {
        if (!final && mode != Supply) {
            panel->showMetrics({{"当前地域", db.name(vertex)},
                         {mode == Distance ? "累计里程" : "累计危险值", QString::number(cost) + units[mode]}});
        } else {
            const auto t = totals(db.graph, atlas->startNode, edges);
            panel->showMetrics({{"里程", QString::number(t.length) + " 里"},
                         {"危险值", QString::number(t.risk)},
                         {"补给", QString::number(t.supply) + " 份"}});
        }
    } else if (mode == Network) {
        panel->showMetrics({{final ? "建设总里程" : "累计里程", QString::number(cost) + " 里"},
                     {final ? "道路数" : "已选道路", QString::number(edges.size()) + " 条"}});
    } else {
        panel->showMetrics({{final ? (tied ? "并列推荐营址" : "推荐营址") : "候选地", names},
                     {"距离总和", QString::number(cost) + " 里"}});
    }
}

void PlanningPage::logResult() {
    const Mode mode = currentMode();
    const auto &result = answers[mode];
    const QString objective = mode <= Supply ? panel->routeLabel(mode) : mode == Network ? "建设总里程" : "距离总和";
    QString event = objective + " " + QString::number(result.value) + units[mode];
    if (mode <= Supply) event = panel->startText() + " → " + panel->endText() + "：" + event;
    else if (mode == Site) event = "推荐营址：" + siteNames(bestSites(result)) + "，" + event;
    if (auto error = db.save(event); !error.isEmpty()) QMessageBox::warning(this, "保存失败", error);
}

void PlanningPage::resetMap(int removed) {
    cancelConnection();
    map->refreshSearch();
    moves.clear();
    cursor = 0;
    for (auto &answer : answers) answer = {};
    if (removed >= 0) candidates.removeAt(removed);
    while (candidates.size() < db.positions.size())
        candidates.push_back(false);
    QStringList names;
    for (int i = 0; i < db.positions.size(); ++i) names << db.name(i);
    panel->refreshRegions(names, removed);
    refresh(false);
}

void PlanningPage::clearRoutes() {
    answers[Distance] = answers[Risk] = answers[Supply] = {};
}

void PlanningPage::routeInputsChanged() {
    clearRoutes();
    cancelConnection();
    if (panel->startIndex() >= 0 && panel->endIndex() >= 0 &&
        panel->startIndex() != panel->endIndex()) map->followIfAutomatic(currentMode());
    refresh(true);
}

void PlanningPage::cancelAction() {
    if (connecting())
        cancelConnection();
    else if (panel->playbackOpen())
        panel->setPlaybackOpen(false);
    else if (busy) {
        routeMode = previousRoute;
        map->followIfAutomatic(currentMode());
        refresh(false);
    } else if (map->clearFocusedSearch()) {
        return;
    } else if (atlas->selectedRoad >= 0 || atlas->preview >= 0) {
        atlas->selectedRoad = atlas->preview = -1;
        atlas->viewport()->update();
    } else if (task() == PlanningTask::Sites)
        render(-1);
}

void PlanningPage::compareSite(int node) {
    const auto &sites = answers[Site].sites;
    for (int i = 0; i < sites.size(); ++i) {
        if (sites[i].vertex != node) continue;
        panel->setPlaybackOpen(true);
        render(i);
        return;
    }
}
