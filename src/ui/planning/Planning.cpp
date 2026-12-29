#include "Planning.h"
#include "ui/Workspace.h"
#include <memory>

namespace {
const QString units[]{" 里", "", " 份", " 里", " 里"};
const QString methods[]{"Dijkstra", "Dijkstra", "回溯搜索", "Kruskal"};
QList<int> displayNodes(const SeqList<int> &nodes) {
    QList<int> list;
    for (int i = 0; i < nodes.size(); ++i) list.append(nodes[i]);
    return list;
}
} // namespace

PlanningPage::PlanningPage(Records &store, QWidget *parent)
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
        editRegion(-1, Atlas::layoutBounds().center());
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
        if (timer.isActive())
            pause();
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
    bindEditing();
    resetMap();
}

void PlanningPage::resizeEvent(QResizeEvent *) {
    panel->setCompact(height() < 720);
}

// 搜索只定位显示对象，不改变任务的输入条件。
void PlanningPage::locateSearchResult(int index, bool road) {
    atlas->clearPreview();
    if (road) {
        if (index < 0 || index >= atlas->roads().size()) return;
        atlas->locateRoad(index);
    } else {
        atlas->locate(index);
        if (!atlas->hasPlan() && !atlas->hasSelection())
            atlas->previewRegion(index);
    }
}

void PlanningPage::selectRegion(int index) {
    if (atlas->connectionSource() >= 0) return finishRoad(index);
    if (panel->playbackOpen()) return;
    if (task() == PlanningTask::Sites) {
        candidates[index] = !candidates[index];
        refresh(true);
    } else if (task() == PlanningTask::Roads && network.disconnected.search(index) >= 0) {
        connectFrom(index);
    } else {
        atlas->previewRegion(index);
        auto *menu = new QMenu(this);
        menu->setAttribute(Qt::WA_DeleteOnClose);
        auto *start = menu->addAction("设为起点");
        menu->addAction("设为终点");
        connect(menu, &QMenu::triggered, this, [this, index, start](QAction *action) {
            if (task() != PlanningTask::Routes) panel->openRoutes();
            panel->setEndpoint(action == start, index);
        });
        connect(menu, &QMenu::aboutToHide, this, [this] {
            atlas->previewRegion(-1);
        });
        menu->popup(atlas->viewport()->mapToGlobal(atlas->mapFromScene(db.position(index))));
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
    route = {};
    network = {};
    camp = {};
    pause();
    panel->resetPlayback();
    atlas->setDisconnected({});
    const Mode mode = currentMode();
    const bool empty = (db.graph().vertexCount() == 0);
    const int start = task() == PlanningTask::Routes ? panel->startIndex() : -1;
    const int end = task() == PlanningTask::Routes ? panel->endIndex() : -1;
    SeqList<int> selected;
    if (!empty && mode == SiteMode)
        for (int i = 0; i < candidates.size(); ++i)
            if (candidates[i]) selected.append(i);
    atlas->setSelection(start, end, displayNodes(selected));
    panel->showError({});
    if (empty) return render(-1);

    QString error;
    if (mode == SiteMode) {
        if (db.validSiteInput(selected)) {
            camp = floyd(db.graph(), selected);
            if (camp.winners.empty()) error = "候选地之间不可达，请检查道路连接。";
        }
    } else if (mode == Network) {
        network = kruskal(db.graph(), db.demo);
        atlas->setDisconnected(displayNodes(network.disconnected));
        record = record && !networkShown;
        if (!network.connected) error = "路网未连通，点选红色地域添加道路。";
    } else if (start < 0 || end < 0) {
        return render(-1);
    } else if (!db.validRouteInput(start, end)) {
        error = "起点和终点不能相同。";
    } else {
        if (mode == Supply) return startSupply(record);
        route = dijkstra(db.graph(), start, end, mode == Risk, db.demo);
    }
    showResult(error, record);
}

// 统一处理有效结果、错误反馈及是否写入操作日志。
void PlanningPage::showResult(QString error, bool record) {
    const auto mode = currentMode();
    const bool valid = hasResult();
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
    // 将本次查询的邻接表交给后台线程，取消后丢弃已排队的结果。
    auto snapshot = std::make_unique<Graph>();
    for (int i = 0; i < db.graph().vertexCount(); ++i)
        snapshot->insertVertex(db.graph().region(i));
    const auto roads = db.roadsInOrder();
    for (int i = 0; i < roads.size(); ++i)
        snapshot->insertEdge(roads[i]);
    worker = std::jthread([this, record, graph = std::move(snapshot), replay = db.demo,
                           start = panel->startIndex(), end = panel->endIndex()](std::stop_token stop) {
        auto answer = maxSupply(*graph, start, end, replay, stop);
        QMetaObject::invokeMethod(this, [this, stop, record, answer] {
            if (stop.stop_requested()) return;
            busy = false;
            route = answer;
            showResult({}, record); }, Qt::QueuedConnection);
    });
}

bool PlanningPage::hasResult() const {
    if (currentMode() == SiteMode) return !camp.winners.empty();
    if (currentMode() == Network) return network.connected;
    return !route.best.vertices.empty();
}

QString PlanningPage::siteNames(const QList<int> &sites) const {
    QStringList names;
    for (int node : sites) names << db.name(node);
    return names.join("、");
}

// 负数表示最终结果；选址逐项比较候选方案，其余任务展示计算步骤。
void PlanningPage::render(int frame) {
    const Mode mode = currentMode();
    const int frames = mode == SiteMode ? camp.sites.size() : mode == Network ? network.steps.size()
                                                                              : route.steps.size();
    const bool valid = hasResult(), final = frame < 0;
    panel->clearResult();
    panel->showView(mode, db.graph().vertexCount() == 0, busy, valid && frames > 0, timer.isActive());
    if (!valid) {
        atlas->showPlan({});
        if (busy) {
            panel->showNotice("正在计算…");
        } else if (mode == SiteMode && db.graph().vertexCount() > 0) {
            int count = 0;
            for (bool selected : candidates)
                if (selected) ++count;
            if (count < 2) panel->showNotice(count == 0 ? "在地图上选择至少两个候选地。" : "再选择一个候选地。");
        }
        return;
    }
    if (!final) {
        panel->showFrame(frame, frames, mode == SiteMode ? QString("方案 %1 / %2").arg(frame + 1).arg(frames) : QString("%1（第 %2 步，共 %3 步）").arg(methods[mode]).arg(frame + 1).arg(frames));
    }
    QList<int> edges;
    if (mode <= Supply) {
        const Path &path = final ? route.best : route.steps[frame];
        const auto &vertices = path.vertices;
        int vertex = vertices[vertices.size() - 1];
        const auto totals = db.pathMetrics(vertices);
        for (int i = 1; i < vertices.size(); ++i) {
            int row = atlas->roadIndex(vertices[i - 1], vertices[i]);
            edges.append(row);
        }
        atlas->showPlan(edges, final ? -1 : vertex);
        if (!final && mode != Supply) {
            panel->showMetrics({{"当前地域", db.name(vertex)},
                                {mode == Distance ? "累计里程" : "累计危险值", QString::number(path.value) + units[mode]}});
        } else {
            panel->showMetrics({{"里程", QString::number(totals.length) + " 里"},
                                {"危险值", QString::number(totals.risk)},
                                {"补给", QString::number(totals.supply) + " 份"}});
        }
    } else if (mode == Network) {
        const SpanningTree &tree = final ? network.tree : network.steps[frame];
        for (int i = 0; i < tree.edges.size(); ++i) {
            const Road &r = tree.edges[i];
            edges.append(atlas->roadIndex(r.a, r.b));
        }
        atlas->showPlan(edges);
        panel->showMetrics({{final ? "建设总里程" : "累计里程", QString::number(tree.length) + " 里"},
                            {final ? "道路数" : "已选道路", QString::number(edges.size()) + " 条"}});
    } else {
        const auto winners = final ? displayNodes(camp.winners) : QList<int>{camp.sites[frame].vertex};
        const long long cost = final ? camp.minimum : camp.sites[frame].sum;
        if (winners.size() == 1) {
            for (int i = 0; i < camp.sites.size(); ++i) {
                const auto path = camp.path(winners[0], camp.sites[i].vertex);
                for (int j = 1; j < path.size(); ++j) {
                    int row = atlas->roadIndex(path[j - 1], path[j]);
                    if (!edges.contains(row)) edges.append(row);
                }
            }
        }
        atlas->showPlan(edges, -1, winners);
        panel->showMetrics({{final ? (winners.size() > 1 ? "并列推荐营址" : "推荐营址") : "候选地", siteNames(winners)},
                            {"距离总和", QString::number(cost) + " 里"}});
    }
}

void PlanningPage::logResult() {
    const Mode mode = currentMode();
    QString error;
    if (mode <= Supply)
        error = db.recordRoute(mode, panel->startIndex(), panel->endIndex(), route.best.value);
    else if (mode == Network) {
        error = db.recordNetwork(network.tree.length);
        networkShown = error.isEmpty();
    } else
        error = db.recordSites(camp.winners, camp.minimum);
    if (!error.isEmpty()) QMessageBox::warning(this, "保存失败", error);
}

// 数据结构变化后更新搜索索引与下拉选项，清理旧下标对应的结果和移动记录。
void PlanningPage::resetMap(int removed) {
    cancelConnection();
    atlas->refreshRoads();
    map->refreshSearch();
    moves.clear();
    cursor = 0;
    networkShown = false;
    if (removed >= 0) candidates.removeAt(removed);
    while (candidates.size() < db.graph().vertexCount())
        candidates.push_back(false);
    QStringList names;
    for (int i = 0; i < db.graph().vertexCount(); ++i) names << db.name(i);
    panel->refreshRegions(names, removed);
    refresh(false);
}

void PlanningPage::routeInputsChanged() {
    cancelConnection();
    if (panel->startIndex() >= 0 && panel->endIndex() >= 0 &&
        panel->startIndex() != panel->endIndex()) map->followIfAutomatic(currentMode());
    refresh(true);
}

// 取消优先处理当前编辑、回放或计算，再处理搜索定位预览。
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
    } else if (atlas->hasPreview()) {
        atlas->clearPreview();
    } else if (task() == PlanningTask::Sites)
        render(-1);
}

void PlanningPage::compareSite(int node) {
    const auto &sites = camp.sites;
    for (int i = 0; i < sites.size(); ++i) {
        if (sites[i].vertex != node) continue;
        panel->setPlaybackOpen(true);
        render(i);
        return;
    }
}
