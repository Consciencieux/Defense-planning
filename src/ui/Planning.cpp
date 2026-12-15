#include "Manage.h"
#include "Planning.h"
#include "Controls.h"
#include <algorithm>

namespace {
QString noBreak(QString text) {
    QString out;
    for (int i = 0; i < text.size(); ++i) {
        if (i > 0 && !(text.at(i - 1).isHighSurrogate() && text.at(i).isLowSurrogate()))
            out += QChar(0x2060);
        out += text.at(i);
    }
    return out;
}
} // namespace

PlanningPage::PlanningPage(Store &store, QHBoxLayout *tasks, QWidget *parent) : QWidget(parent), db(store) {
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(20, 6, 20, 12);
    outer->setSpacing(12);
    taskGroup = new QButtonGroup(this);
    const QStringList taskNames{"路径查询", "道路建设", "军营选址"};
    for (int i = 0; i < taskNames.size(); ++i) {
        auto *b = Ui::button(taskNames[i]);
        b->setProperty("segment", true);
        b->setCheckable(true);
        taskGroup->addButton(b, i);
        tasks->addWidget(b);
    }
    taskGroup->button(0)->setChecked(true);

    auto *body = new QHBoxLayout;
    body->setSpacing(18);
    outer->addLayout(body, 1);

    auto *mapCard = new QFrame;
    auto *mapBox = new QVBoxLayout(mapCard);
    mapBox->setContentsMargins(0, 0, 0, 0);
    mapBox->setSpacing(0);
    mapHint = Ui::label("", "muted");
    display = new QComboBox;
    display->addItems({"道路里程（里）", "道路危险值", "地域补给"});
    display->setAccessibleName("地图标注");
    cancelRoad = Ui::button("取消连路");
    cancelRoad->hide();
    zoomOut = Ui::button("−");
    zoomIn = Ui::button("＋");
    auto *fit = Ui::button("全图");
    zoomOut->setAccessibleName("缩小地图");
    zoomIn->setAccessibleName("放大地图");
    auto *mapTools = new QHBoxLayout;
    mapTools->setContentsMargins(0, 0, 0, 8);
    mapTools->setSpacing(8);
    mapTools->addWidget(display);
    mapTools->addWidget(cancelRoad);
    mapTools->addStretch();
    mapTools->addWidget(zoomOut);
    mapTools->addWidget(zoomIn);
    mapTools->addWidget(fit);
    mapBox->addLayout(mapTools);
    atlas = new Atlas(db);
    mapBox->addWidget(atlas, 1);
    auto *mapFooter = new QHBoxLayout;
    mapFooter->setContentsMargins(14, 9, 14, 10);
    mapLegend = Ui::label("", "muted");
    mapFooter->addWidget(mapLegend);
    mapFooter->addStretch();
    mapFooter->addWidget(mapHint);
    mapBox->addLayout(mapFooter);
    body->addWidget(mapCard, 1);

    auto *panel = new QFrame;
    panel->setObjectName("controlPanel");
    panel->setFixedWidth(318);
    auto *side = new QVBoxLayout(panel);
    sideLayout = side;
    side->setContentsMargins(16, 2, 4, 8);
    side->setSpacing(10);

    inputStack = new QStackedWidget;
    inputStack->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto *pathPage = new QWidget;
    auto *path = new QVBoxLayout(pathPage);
    path->setContentsMargins(0, 0, 0, 0);
    path->setSpacing(9);
    auto *metrics = new QHBoxLayout;
    metrics->setSpacing(6);
    metricGroup = new QButtonGroup(this);
    const QStringList metricNames{"最短里程", "最低危险", "最多补给"};
    for (int i = 0; i < metricNames.size(); ++i) {
        auto *b = Ui::button(metricNames[i]);
        b->setProperty("segment", true);
        b->setCheckable(true);
        b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        b->setStyleSheet("padding-left: 6px; padding-right: 6px;");
        metricGroup->addButton(b, i);
        metrics->addWidget(b);
    }
    metricGroup->button(0)->setChecked(true);
    path->addLayout(metrics);
    path->addSpacing(4);
    auto *endpointForm = new QFormLayout;
    endpointForm->setContentsMargins(0, 0, 0, 0);
    endpointForm->setHorizontalSpacing(12);
    endpointForm->setVerticalSpacing(10);
    from = new QComboBox;
    to = new QComboBox;
    endpointForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    for (auto combo : {from, to})
        combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    endpointForm->addRow("起点", from);
    endpointForm->addRow("终点", to);
    path->addLayout(endpointForm);
    inputStack->addWidget(pathPage);

    auto *networkPage = new QWidget;
    auto *network = new QVBoxLayout(networkPage);
    network->setContentsMargins(0, 0, 0, 0);
    auto *networkText = Ui::label("按总里程最短的方案连接全部地域。", "muted");
    networkText->setWordWrap(true);
    network->addWidget(networkText);
    inputStack->addWidget(networkPage);

    auto *sitePage = new QWidget;
    auto *site = new QVBoxLayout(sitePage);
    site->setContentsMargins(0, 0, 0, 0);
    site->setSpacing(8);
    siteCriterion = Ui::label("选出到其余候选地的距离总和最小的地域。", "muted");
    siteCriterion->setWordWrap(true);
    site->addWidget(siteCriterion);
    auto *candidateHeader = new QHBoxLayout;
    candidateHeader->addWidget(Ui::label("候选地域", "fieldLabel"));
    candidateHeader->addStretch();
    candidateCount = Ui::label("", "muted");
    candidateHeader->addWidget(candidateCount);
    site->addLayout(candidateHeader);
    choices = new QListWidget;
    choices->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Ignored);
    choices->setSelectionMode(QAbstractItemView::MultiSelection);
    choices->setAccessibleName("候选地域");
    site->addWidget(choices, 1);
    inputStack->addWidget(sitePage);
    side->addWidget(inputStack);

    emptyHint = Ui::label("暂无地域数据", "sectionTitle");
    emptyHint->hide();
    side->addWidget(emptyHint);
    emptyAction = Ui::button("新增地域", "primary");
    emptyAction->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    emptyAction->hide();
    side->addWidget(emptyAction);
    connect(emptyAction, &QPushButton::clicked, this, [this] {
        if (editRecord(this, db, Regions, -1, atlas->sceneRect().center())) resetMap();
    });

    solve = Ui::button("开始规划", "primary");
    side->addWidget(solve);
    resultHint = Ui::label("", "resultHint");
    resultHint->setWordWrap(true);
    side->addWidget(resultHint);
    resultName = Ui::label("", "resultName");
    resultName->setWordWrap(true);
    side->addWidget(resultName);
    resultValue = Ui::label("", "resultValue");
    side->addWidget(resultValue);
    detail = Ui::label();
    detail->setTextFormat(Qt::RichText);
    detail->setWordWrap(true);
    detail->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    detail->setTextInteractionFlags(Qt::TextSelectableByMouse);
    resultScroll = new QScrollArea;
    resultScroll->setWidgetResizable(true);
    resultScroll->setWidget(detail);

    advancedToggle = Ui::button("查看计算过程", "textButton");
    advancedToggle->setCheckable(true);
    side->addWidget(advancedToggle, 0, Qt::AlignLeft);
    advancedArea = new QWidget;
    auto *advanced = new QVBoxLayout(advancedArea);
    advanced->setContentsMargins(0, 0, 0, 0);
    advanced->setSpacing(8);
    method = Ui::label("", "muted");
    advanced->addWidget(method);
    auto *playback = new QHBoxLayout;
    play = Ui::button("回放");
    next = Ui::button("单步执行");
    playback->addWidget(play);
    playback->addWidget(next);
    advanced->addLayout(playback);
    side->addWidget(advancedArea);
    side->addWidget(resultScroll, 1);
    bottomFill = new QWidget;
    bottomFill->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    side->addWidget(bottomFill, 1);
    body->addWidget(panel);

    connect(taskGroup, &QButtonGroup::idToggled, this, [this](int i, bool on) {
        if (on) setTask(i);
    });
    connect(metricGroup, &QButtonGroup::idToggled, this, [this](int, bool on) {
        if (!on) return;
        display->setCurrentIndex(mode() == Risk ? 1 : 0);
        clearResult();
    });
    connect(from, &QComboBox::currentIndexChanged, this, [this] {
        updateSelection();
        clearResult();
    });
    connect(to, &QComboBox::currentIndexChanged, this, [this] {
        updateSelection();
        clearResult();
    });
    connect(choices, &QListWidget::itemSelectionChanged, this, [this] {
        updateSelection();
        clearResult();
    });
    connect(solve, &QPushButton::clicked, this, &PlanningPage::compute);
    connect(advancedToggle, &QPushButton::toggled, this, [this](bool expanded) {
        advancedArea->setVisible(expanded);
        inputStack->setVisible(!expanded);
        solve->setVisible(!expanded);
        advancedToggle->setText(expanded ? "收起计算过程" : "查看计算过程");
        if (!expanded) {
            timer.stop();
            play->setText("回放");
            if (result.vertex >= 0) render(-1);
        }
    });
    connect(next, &QPushButton::clicked, this, [this] {
        timer.stop();
        play->setText("回放");
        step();
    });
    connect(&timer, &QTimer::timeout, this, &PlanningPage::step);
    connect(play, &QPushButton::clicked, this, [this] {
        if (timer.isActive()) {
            timer.stop();
            play->setText("回放");
        } else {
            timer.start(1100);
            play->setText("暂停");
            step();
        }
    });
    atlas->viewChanged = [this] {
        zoomOut->setEnabled(!atlas->atMinimumZoom());
        zoomIn->setEnabled(!atlas->atMaximumZoom());
    };
    connect(zoomOut, &QPushButton::clicked, this, [this] { atlas->zoom(.8); });
    connect(zoomIn, &QPushButton::clicked, this, [this] { atlas->zoom(1.25); });
    connect(fit, &QPushButton::clicked, atlas, &Atlas::fit);
    connect(display, &QComboBox::currentIndexChanged, this, [this](int index) {
        atlas->showRisk = index == 1;
        atlas->showSupply = index == 2;
        atlas->viewport()->update();
    });
    connect(cancelRoad, &QPushButton::clicked, this, &PlanningPage::cancelConnection);
    atlas->select = [this](int index) {
        if (atlas->source >= 0) {
            int source = atlas->source;
            if (source == index) {
                mapHint->setText("请选择另一个地域");
                return;
            }
            for (auto road : db.graph.roads) {
                if (std::minmax(road.a, road.b) == std::minmax(source, index)) {
                    mapHint->setText("两地已有道路，请选择其他地域");
                    return;
                }
            }
            cancelConnection();
            if (editRecord(this, db, Roads, -1, {}, source, index)) resetMap();
            return;
        }
        if (task() == 2) {
            auto *item = choices->item(index);
            item->setSelected(!item->isSelected());
        } else if (task() == 0) {
            (pickStart ? from : to)->setCurrentIndex(index);
            pickStart = !pickStart;
            mapHint->setText(pickStart ? "" : "请选择终点");
        }
    };
    atlas->relocate = [this](int) {
        Store data = db;
        data.positions = atlas->draft;
        if (auto error = data.save("调整地图布局"); !error.isEmpty())
            QMessageBox::warning(this, "保存失败", error);
        else
            db = std::move(data);
    };
    atlas->context = [this](int node, int road, QPointF point, QPoint global) {
        mapMenu(node, road, point, global);
    };
    setTask(0);
    resetMap();
    zoomOut->setEnabled(!atlas->atMinimumZoom());
    zoomIn->setEnabled(!atlas->atMaximumZoom());
}

PlanningPage::~PlanningPage() {
    worker.request_stop();
    timer.stop();
}

Mode PlanningPage::mode() const {
    if (task() == 0) return Mode(metricGroup->checkedId());
    return task() == 1 ? Network : Site;
}

void PlanningPage::setTask(int index) {
    inputStack->setCurrentIndex(index);
    cancelConnection();
    pickStart = true;
    display->setCurrentIndex(index == 2 ? 2 : mode() == Risk ? 1 : 0);
    clearResult();
}

void PlanningPage::updateInputSizing() {
    if (!sideLayout) return;
    if (task() == 2) {
        siteCriterion->setVisible(result.vertex < 0);
        inputStack->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
        if (result.vertex >= 0) {
            sideLayout->setStretchFactor(inputStack, 0);
            inputStack->setFixedHeight(160);
        } else {
            inputStack->setMaximumHeight(360);
            inputStack->setMinimumHeight(210);
            sideLayout->setStretchFactor(inputStack, 1);
        }
    } else {
        sideLayout->setStretchFactor(inputStack, 0);
        inputStack->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
        inputStack->setFixedHeight(task() == 0 ? 148 : 56);
    }
}

void PlanningPage::updateEmptyState() {
    const bool empty = db.positions.isEmpty();
    inputStack->setVisible(!empty);
    solve->setVisible(!empty);
    emptyHint->setVisible(empty);
    emptyAction->setVisible(empty);
    display->setEnabled(!empty);
}

void PlanningPage::updateSelection() {
    atlas->startNode = atlas->endNode = -1;
    atlas->chosen.clear();
    if (task() == 0) {
        atlas->startNode = from->currentIndex();
        atlas->endNode = to->currentIndex();
    } else if (task() == 2) {
        for (auto *item : choices->selectedItems())
            atlas->chosen << choices->row(item);
    }
    candidateCount->setText(QString("已选 %1 个").arg(atlas->chosen.size()));
    atlas->viewport()->update();
}

void PlanningPage::clearResult() {
    ++generation;
    worker.request_stop();
    timer.stop();
    result = {};
    frame = -1;
    solve->setText("开始规划");
    resultHint->setObjectName("resultHint");
    resultHint->style()->unpolish(resultHint);
    resultHint->style()->polish(resultHint);
    resultHint->hide();
    resultName->hide();
    resultValue->hide();
    resultScroll->hide();
    bottomFill->show();
    advancedToggle->hide();
    advancedToggle->setChecked(false);
    advancedArea->hide();
    play->setText("回放");
    play->setEnabled(false);
    next->setEnabled(false);
    atlas->active.clear();
    atlas->focusNode = -1;
    mapLegend->setText(QString("%1 个地域，%2 条道路").arg(db.positions.size()).arg(db.graph.roads.size()));
    updateSelection();
    updateInputSizing();
}

void PlanningPage::showError(const QString &message) {
    resultHint->setObjectName("error");
    resultHint->style()->unpolish(resultHint);
    resultHint->style()->polish(resultHint);
    resultHint->setText(message);
    resultHint->show();
    resultName->hide();
    resultValue->hide();
    resultScroll->hide();
    advancedToggle->hide();
}

void PlanningPage::compute() {
    if (solve->text() == "取消计算") {
        clearResult();
        return;
    }
    clearResult();
    int start = from->currentIndex(), end = to->currentIndex();
    Mode currentMode = mode();
    if (start < 0) {
        showError("请先在地图空白处右击，新增地域。");
        return;
    }
    if (currentMode <= Supply && start == end) {
        showError("起点和终点必须是两个不同的地域。");
        return;
    }
    if (currentMode == Site && atlas->chosen.size() < 2) {
        showError("请至少选择两个候选地域。");
        return;
    }
    solve->setText("取消计算");
    resultHint->setText("计算中…");
    resultHint->show();
    std::vector<int> candidates(atlas->chosen.begin(), atlas->chosen.end());
    std::sort(candidates.begin(), candidates.end());
    worker = std::jthread(
        [this, id = generation, graph = db.graph, currentMode, start, end, candidates](std::stop_token token) {
            auto answer = plan(graph, currentMode, start, end, candidates, token);
            QMetaObject::invokeMethod(
                this,
                [this, id, currentMode, answer = std::move(answer)]() mutable {
                    if (id != generation) return;
                    solve->setText("开始规划");
                    result = std::move(answer);
                    if (result.vertex < 0) {
                        if (currentMode == Network)
                            showError("当前路网不连通，请先补充连接道路。");
                        else if (currentMode == Site)
                            showError("候选地域之间不可达，请检查道路连接。");
                        else
                            showError("起点和终点之间没有可达路径，请检查道路连接。");
                        return;
                    }
                    advancedToggle->setVisible(!result.steps.empty());
                    play->setEnabled(!result.steps.empty());
                    next->setEnabled(play->isEnabled());
                    render(-1);
                    logResult();
                },
                Qt::QueuedConnection);
        });
}

void PlanningPage::logResult() {
    QString event = resultName->text() + " " + resultValue->text();
    if (mode() <= Supply) event = from->currentText() + " → " + to->currentText() + "  " + event;
    if (auto error = db.save(event); !error.isEmpty()) QMessageBox::warning(this, "保存失败", error);
}

void PlanningPage::step() {
    if (frame + 1 >= int(result.steps.size())) {
        timer.stop();
        play->setText("回放");
        render(-1);
    } else {
        render(frame + 1);
    }
}

void PlanningPage::render(int index) {
    frame = index;
    Mode currentMode = mode();
    bool final = index < 0;
    Step step = final ? Step{result.vertex, result.value, result.edges} : result.steps[index];
    atlas->active = step.edges;
    atlas->focusNode = currentMode == Network ? -1 : step.vertex;
    atlas->viewport()->update();

    const QStringList names{"Dijkstra", "Dijkstra", "回溯搜索", "Kruskal", "Floyd"};
    method->setText(QString("%1 · 共 %2 步").arg(names[currentMode]).arg(result.steps.size()));
    const QStringList headings{"最短里程", "最低危险值", "最多补给", "建设总里程", "距离总和"};
    const QStringList units{" 里", "", " 份", " 里", " 里"};
    QString title = headings[currentMode];
    if (currentMode == Site) title = db.name(step.vertex) + "：到其余候选地的距离总和";
    if (!final) {
        QString subject = currentMode == Network  ? "已选道路总长"
                          : currentMode == Supply ? "当前最高补给"
                                                  : db.name(step.vertex);
        if (currentMode == Site) subject = db.name(step.vertex) + "：到其余候选地的距离总和";
        else if (currentMode == Risk) subject += "的累计危险值";
        title = QString("第 %1 步 · %2").arg(index + 1).arg(subject);
    }
    resultName->setText(title);
    resultValue->setText(QString::number(step.value) + units[currentMode]);
    resultName->show();
    resultValue->show();
    resultHint->hide();
    bottomFill->hide();
    resultScroll->show();

    QStringList rows;
    auto row = [&](const QString &name, const QString &value) {
        rows << QString("<tr><td style='color:#66717d;padding:5px 10px 5px 0'>%1</td>"
                        "<td align='right' style='padding:5px 0'>%2</td></tr>")
                    .arg(name.toHtmlEscaped(), value.toHtmlEscaped());
    };
    QString route;
    if (currentMode <= Supply) {
        int node = from->currentIndex();
        long long length = 0, risk = 0, supply = db.graph.regions[node].supply;
        QStringList path{db.name(node)};
        for (int edge : step.edges) {
            auto road = db.graph.roads[edge];
            node = road.a == node ? road.b : road.a;
            path << db.name(node);
            length += road.length;
            risk += road.risk;
            supply += db.graph.regions[node].supply;
        }
        QStringList stops;
        for (const auto &stop : path)
            stops << "<span style=\"white-space:nowrap\">" + noBreak(stop).toHtmlEscaped() + "</span>";
        route = "<p style='line-height:150%'>" + stops.join(" → ") + "</p>";
        if (currentMode != Distance) row("总里程", QString::number(length) + " 里");
        if (currentMode != Risk) row("累计危险值", QString::number(risk));
        if (currentMode != Supply) row("补给总量", QString::number(supply) + " 份");
    } else if (currentMode == Network) {
        for (int edge : step.edges) {
            auto road = db.graph.roads[edge];
            row(db.name(road.a) + " 至 " + db.name(road.b), QString::number(road.length) + " 里");
        }
    } else {
        for (auto &item : result.steps) {
            if (item.vertex == step.vertex) {
                if (!final) break;
                continue;
            }
            row(db.name(item.vertex), QString::number(item.value) + " 里");
        }
    }
    detail->setText(route + "<table width='100%' cellspacing='0'>" + rows.join("") + "</table>");
    resultScroll->verticalScrollBar()->setValue(0);
    updateInputSizing();
}

void PlanningPage::cancelConnection() {
    atlas->source = -1;
    cancelRoad->hide();
    mapHint->clear();
    atlas->viewport()->update();
}

void PlanningPage::mapMenu(int node, int road, QPointF point, QPoint global) {
    if (atlas->source >= 0) {
        cancelConnection();
        return;
    }
    QMenu menu(this);
    if (node < 0 && road < 0) {
        auto *add = menu.addAction("新增地域");
        if (menu.exec(global) != add) return;
        QPointF location(qBound(48., point.x(), 872.), qBound(36., point.y(), 580.));
        for (auto other : db.positions) {
            if (qAbs(other.x() - location.x()) < 86 && qAbs(other.y() - location.y()) < 48) {
                QToolTip::showText(global, "离已有地域太近，请换个位置", atlas);
                return;
            }
        }
        if (editRecord(this, db, Regions, -1, location)) resetMap();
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
    auto *action = menu.exec(global);
    if (!action) return;
    if (action == link) {
        atlas->source = node;
        cancelRoad->show();
        mapHint->setText("请选择道路终点");
    } else if (action == edit) {
        if (editRecord(this, db, kind, index)) resetMap();
    } else if (action == remove && removeMapRecord(this, db, kind, index)) {
        resetMap(node);
    }
}

void PlanningPage::resetMap(int removed) {
    cancelConnection();
    auto previous = [removed](int i) { return i + (removed >= 0 && i >= removed); };
    int start = from->currentIndex(), end = to->currentIndex();
    QSet<int> selected;
    for (auto *item : choices->selectedItems()) selected.insert(choices->row(item));
    int oldCount = choices->count();
    QSignalBlocker a(from), b(to), c(choices);
    from->clear();
    to->clear();
    choices->clear();
    for (int i = 0; i < db.positions.size(); ++i) {
        from->addItem(db.name(i));
        to->addItem(db.name(i));
        choices->addItem(db.name(i));
        int old = previous(i);
        if (old == start) from->setCurrentIndex(i);
        if (old == end) to->setCurrentIndex(i);
        choices->item(i)->setSelected(oldCount ? selected.contains(old) : i < 5);
    }
    if (end < 0 || end == removed || oldCount == 1) to->setCurrentIndex(to->count() - 1);
    pickStart = true;
    clearResult();
    updateEmptyState();
}
