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
    connect(tasks, &QButtonGroup::idClicked, this, [this](int) {
        cancelConnection();
        pickStart = true;
        atlas->fit();
        display->setCurrentIndex(0);
        refresh(true);
    });
    auto changed = [this] {
        pickStart = true;
        cancelConnection();
        refresh(true);
    };
    connect(from, &QComboBox::currentIndexChanged, this, changed);
    connect(to, &QComboBox::currentIndexChanged, this, changed);
    connect(choices, &QListWidget::itemSelectionChanged, this, [this] { refresh(true); });
    resetMap();
}

void PlanningPage::buildMap() {
    atlas = new Atlas(db, this);
    atlas->switchRoute = [this] { selectRoute(mode == Distance ? Risk : Distance); };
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
    auto *icon = Ui::button("", "iconButton");
    icon->setFixedSize(28, 28);
    icon->setAccessibleName("地图图层");
    Ui::glyph(icon, Ui::LineIcon::Layers);
    layers->addWidget(icon);
    display = new QComboBox;
    display->setObjectName("mapDisplay");
    display->setAccessibleName("地图标注");
    display->addItems({"路网", "里程", "危险值", "补给"});
    display->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    display->setFixedWidth(146);
    layers->addWidget(display);
    connect(icon, &QPushButton::clicked, display, &QComboBox::showPopup);
    connect(display, &QComboBox::currentIndexChanged, this, [this](int index) {
        atlas->layer = index;
        atlas->viewport()->update();
    });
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
        if (task() == 2) {
            auto *item = choices->item(index);
            item->setSelected(!item->isSelected());
        } else if (task() == 0) {
            QSignalBlocker blocker(pickStart ? from : to);
            (pickStart ? from : to)->setCurrentIndex(index);
            pickStart = !pickStart;
            refresh(pickStart);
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
}

void PlanningPage::resizeEvent(QResizeEvent *) {
    const bool compact = height() < 720;
    railLayout->setSpacing(compact ? 5 : 10);
    for (auto *row : option)
        row->setFixedHeight(compact ? 49 : 56);
    detail->setStyleSheet(compact ? "QTreeWidget::item {height:24px;}" : "");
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
        pickStart = true;
        cancelConnection();
        refresh(true);
    });
    group->addWidget(endpoints);
    routes = new QWidget;
    auto *list = new QVBoxLayout(routes);
    list->setSpacing(2);
    list->setContentsMargins(0, 0, 0, 0);
    for (int i = 0; i < 3; ++i) {
        auto *row = option[i] = Ui::button("", "route");
        row->setCheckable(true);
        row->setFixedHeight(56);
        auto *box = new QGridLayout(row);
        box->setContentsMargins(12, 6, 12, 6);
        box->setVerticalSpacing(2);
        box->setHorizontalSpacing(9);
        swatch[i] = Ui::label();
        swatch[i]->setFixedSize(11, 11);
        box->addWidget(swatch[i], 0, 0);
        box->addWidget(Ui::label(objectives[i], "optionTitle"), 0, 1);
        box->setColumnStretch(1, 1);
        value[i] = Ui::label("", "optionValue");
        box->addWidget(value[i], 0, 2, Qt::AlignRight);
        info[i] = Ui::label("", "muted");
        box->addWidget(info[i], 1, 1);
        supply[i] = Ui::label("", "muted");
        box->addWidget(supply[i], 1, 2, Qt::AlignRight);
        connect(row, &QPushButton::clicked, this, [this, i] { selectRoute(Mode(i)); });
        list->addWidget(row);
    }
    group->addWidget(routes);
    candidates = new QWidget;
    auto *site = new QVBoxLayout(candidates);
    site->setContentsMargins(0, 0, 0, 0);
    choices = new QListWidget;
    choices->setSelectionMode(QAbstractItemView::MultiSelection);
    choices->setAccessibleName("候选地域");
    choices->setViewMode(QListView::IconMode);
    choices->setMovement(QListView::Static);
    choices->setResizeMode(QListView::Adjust);
    choices->setGridSize(QSize(71, 36));
    choices->setSpacing(0);
    choices->setFixedHeight(120);
    choices->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    choices->setWordWrap(false);
    choices->setTextElideMode(Qt::ElideRight);
    site->addWidget(choices);
    group->addWidget(candidates);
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
    detail = new QTreeWidget;
    detail->setColumnCount(2);
    detail->setHeaderHidden(true);
    detail->setRootIsDecorated(false);
    detail->setMouseTracking(true);
    detail->setCursor(Qt::PointingHandCursor);
    detail->setSelectionMode(QAbstractItemView::NoSelection);
    detail->setAccessibleName("方案明细");
    detail->header()->setStretchLastSection(false);
    detail->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    detail->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    detail->viewport()->installEventFilter(this);
    connect(detail, &QTreeWidget::itemClicked, this,
            [this](QTreeWidgetItem *item) { atlas->locate(item->data(0, Qt::UserRole).toInt()); });
    connect(detail, &QTreeWidget::itemEntered, this, [this](QTreeWidgetItem *item, int) {
        atlas->preview = item->data(0, Qt::UserRole).toInt();
        atlas->viewport()->update();
    });
    side->addWidget(detail, 1);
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
        inputs->setVisible(!on && mode != Network && !db.positions.empty());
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

bool PlanningPage::eventFilter(QObject *object, QEvent *event) {
    if (event->type() == QEvent::Leave && object == detail->viewport()) {
        atlas->preview = -1;
        atlas->viewport()->update();
    }
    return QWidget::eventFilter(object, event);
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
    answers = {};
    mode = task() == 1 ? Network : task() == 2 ? Site : (mode == Risk ? Risk : Distance);
    bool empty = db.positions.empty();
    emptyAction->setVisible(empty);
    inputs->setVisible(!empty && mode != Network);
    endpoints->setVisible(mode <= Supply);
    candidates->setVisible(mode == Site);
    atlas->startNode = task() == 0 ? from->currentIndex() : -1;
    atlas->endNode = task() == 0 && pickStart ? to->currentIndex() : -1;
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
        for (int i = 0; i < choices->count(); ++i)
            if (choices->item(i)->isSelected()) {
                ids.push_back(i);
                atlas->chosen << i;
            }
        if (ids.size() < 2)
            error = "请至少选择两个候选地域。";
        else {
            answers[Site] = plan(db.graph, Site, 0, 0, ids);
            if (answers[Site].vertex < 0) error = "候选地域之间不可达，请检查道路连接。";
        }
    } else if (mode == Network) {
        answers[Network] = plan(db.graph, Network, 0, 0);
        if (answers[Network].vertex < 0) error = "路网尚未连通，请先补充连接道路。";
    } else if (!pickStart) {
        QSignalBlocker blocker(to);
        to->setCurrentIndex(-1);
    } else if (atlas->startNode < 0 || atlas->endNode < 0)
        error = "请选择两个地域。";
    else if (atlas->startNode == atlas->endNode)
        error = "起点和终点必须是两个不同的地域。";
    else {
        for (auto m : {Distance, Risk})
            answers[m] = plan(db.graph, m, atlas->startNode, atlas->endNode);
        if (answers[Distance].vertex < 0) error = "起点和终点之间没有可达路径。";
    }
    message->setText(error);
    message->setVisible(!error.isEmpty());
    routes->setVisible(mode <= Supply && answers[Distance].vertex >= 0);
    render(-1);
    if (record && answers[mode].vertex >= 0) logResult();
}

void PlanningPage::selectRoute(Mode desired) {
    if (busy) {
        ++generation;
        worker.request_stop();
        busy = false;
        if (desired == Supply) {
            render(-1);
            return;
        }
    }
    if (desired != Supply || answers[Supply].vertex >= 0) {
        mode = desired;
        render(-1);
        logResult();
        return;
    }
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
                selectRoute(Supply);
            },
            Qt::QueuedConnection);
    });
}

void PlanningPage::render(int frame) {
    auto &result = answers[mode];
    const bool valid = result.vertex >= 0, final = frame < 0;
    atlas->caption.clear();
    atlas->alternate.clear();
    atlas->active.clear();
    atlas->focusNode = atlas->preview = -1;
    atlas->viewport()->update();
    title->setVisible(valid && (!final || mode > Supply));
    summary->setVisible(valid && mode == Site);
    toggle->setVisible(db.demo && valid && !result.steps.empty());
    toggle->setEnabled(!busy);
    detail->clear();
    if (!valid) return;
    const Step step = final ? Step{result.vertex, result.value, result.edges} : result.steps[frame];
    atlas->active = step.edges;
    if (mode == Site || (!final && mode != Network)) atlas->focusNode = step.vertex;
    if (!final) {
        QSignalBlocker block(scrubber);
        scrubber->setRange(0, int(result.steps.size()) - 1);
        scrubber->setValue(frame);
        method->setText(QString("%1（第 %2 步，共 %3 步）")
                            .arg(methods[mode]).arg(frame + 1).arg(result.steps.size()));
    }
    auto row = [&](QString name, QString number, int node) {
        auto *item = new QTreeWidgetItem(detail, {name, number});
        item->setToolTip(0, name);
        item->setData(0, Qt::UserRole, node);
        item->setTextAlignment(1, Qt::AlignRight | Qt::AlignVCenter);
    };
    QString amount = QString::number(step.value) + units[mode];
    if (mode <= Supply) {
        if (final) {
            if (mode != Supply) {
                const auto &other = answers[mode == Distance ? Risk : Distance];
                for (int e : other.edges)
                    if (std::find(step.edges.begin(), step.edges.end(), e) == step.edges.end())
                        atlas->alternate.push_back(e);
                auto t = totals(db.graph, atlas->startNode, other.edges);
                atlas->alternateCaption = QString::number(t.length) + " 里";
            }
            atlas->caption = mode == Risk
                                 ? QString::number(totals(db.graph, atlas->startNode, step.edges).length) + " 里"
                                 : amount;
            for (int i = 0; i < 3; ++i) {
                auto &r = answers[i];
                option[i]->setChecked(i == mode);
                swatch[i]->setStyleSheet(
                    i == mode ? "background:#1578ff;border-radius:5px;"
                    : i != Supply && !atlas->alternate.empty()
                        ? "background:#969bea;border-radius:5px;"
                        : "background:transparent;border:1px solid #989dac;border-radius:5px;");
                info[i]->setVisible(r.vertex >= 0);
                supply[i]->setVisible(r.vertex >= 0);
                if (r.vertex < 0) {
                    value[i]->setText(busy ? "取消计算" : "计算");
                    info[i]->clear();
                    supply[i]->clear();
                } else {
                    auto t = totals(db.graph, atlas->startNode, r.edges);
                    value[i]->setText(QString::number(t.length) + " 里");
                    info[i]->setText(QString("危险值 %1").arg(t.risk));
                    supply[i]->setText(QString("补给 %1 份").arg(t.supply));
                }
                option[i]->setAccessibleName(
                    QStringList{objectives[i], value[i]->text(), info[i]->text(), supply[i]->text()}.join(' ').trimmed());
            }
        }
        int node = atlas->startNode;
        if (!final) {
            if (mode == Supply)
                title->setText(amount);
            else
                title->setText(QString(mode == Risk ? "到%1的危险值为 %2" : "到%1的距离为 %2")
                                   .arg(db.name(step.vertex), amount));
        }
        row(db.name(node), "起点", node);
        for (int i : step.edges) {
            auto r = db.graph.roads[i];
            node = node == r.a ? r.b : r.a;
            row(db.name(node), QString("%1 里").arg(r.length), node);
        }
    } else if (mode == Network) {
        title->setText("总里程   " + amount);
        for (int i : step.edges) {
            auto r = db.graph.roads[i];
            row(db.name(r.a) + "至" + db.name(r.b), QString::number(r.length) + " 里", r.b);
        }
    } else {
        title->setText(db.name(step.vertex));
        summary->setText("总距离    " + amount);
        auto ranking = result.steps;
        if (!final) ranking.resize(frame + 1);
        std::stable_sort(ranking.begin(), ranking.end(), [](auto &a, auto &b) { return a.value < b.value; });
        for (auto &entry : ranking)
            row(db.name(entry.vertex), QString::number(entry.value) + " 里", entry.vertex);
    }
    detail->scrollToTop();
}

void PlanningPage::logResult() {
    const auto &result = answers[mode];
    QString event = objectives[mode] + " " + QString::number(result.value) + units[mode];
    if (mode <= Supply) event = from->currentText() + " → " + to->currentText() + "  " + event;
    if (mode == Site) event = "军营选址 " + db.name(result.vertex) + "  " + event;
    if (auto error = db.save(event); !error.isEmpty()) QMessageBox::warning(this, "保存失败", error);
}

void PlanningPage::cancelConnection() {
    atlas->source = -1;
    cancelRoad->hide();
    setMapHint("");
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
        QPointF location(qBound(46., point.x(), 874.), qBound(28., point.y(), 582.));
        for (auto other : db.positions) {
            if (qAbs(other.x() - location.x()) < 88 && qAbs(other.y() - location.y()) < 52) {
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
        setMapHint("");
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
    for (auto *item : choices->selectedItems())
        selected.insert(choices->row(item));
    int oldCount = choices->count();
    QSignalBlocker a(from), b(to), c(choices);
    from->clear();
    to->clear();
    choices->clear();
    for (int i = 0; i < db.positions.size(); ++i) {
        from->addItem(db.name(i));
        to->addItem(db.name(i));
        choices->addItem(db.name(i));
        choices->item(i)->setToolTip(db.name(i));
        choices->item(i)->setSizeHint({70, 32});
        int old = previous(i);
        if (old == start) from->setCurrentIndex(i);
        if (old == end) to->setCurrentIndex(i);
        choices->item(i)->setSelected(oldCount ? selected.contains(old) : i < 5);
    }
    if (end < 0 || end == removed || oldCount == 1) to->setCurrentIndex(to->count() - 1);
    pickStart = true;
    refresh(false);
}
