#include "PlanningPanel.h"
#include "ui/Workspace.h"

namespace {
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

PlanningPanel::PlanningPanel(QWidget *parent) : QFrame(parent) {
    setObjectName("plannerRail");
    setFixedWidth(336);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Maximum);
    railLayout = new QVBoxLayout(this);
    auto *side = railLayout;
    side->setContentsMargins(15, 15, 15, 11);
    side->setSpacing(10);
    auto *brand = Ui::identity();
    brand->setContentsMargins(4, 1, 2, 4);
    side->addLayout(brand);
    auto *tabs = new QHBoxLayout;
    tabs->setSpacing(2);
    tasks = new QButtonGroup(this);
    const QString taskLabels[]{"路径查询", "道路建设", "军营选址"};
    for (int i = 0; i < 3; ++i) {
        auto *button = Ui::button(taskLabels[i], "task");
        button->setCheckable(true);
        button->setFixedHeight(32);
        button->setShortcut(QKeySequence(QString("Ctrl+%1").arg(i + 1)));
        button->setToolTip(taskLabels[i] + "  " + button->shortcut().toString(QKeySequence::NativeText));
        tasks->addButton(button, i);
        tabs->addWidget(button, 1);
    }
    tasks->button(0)->setChecked(true);
    connect(tasks, &QButtonGroup::idToggled, this, [this](int id, bool checked) {
        if (checked) emit taskChanged(PlanningTask(id));
    });
    side->addLayout(tabs);
    side->addWidget(Ui::hairline());
    buildRouteInputs(side);
    emptyAction = Ui::button("新增地域", "primary");
    connect(emptyAction, &QPushButton::clicked, this, &PlanningPanel::addRegionRequested);
    side->addWidget(emptyAction);
    message = Ui::label("", "error");
    message->setWordWrap(true);
    side->addWidget(message);
    summary = Ui::label("", "muted");
    summary->setContentsMargins(5, 0, 4, 0);
    summary->setWordWrap(true);
    side->addWidget(summary);
    buildMetrics(side);
    cancelSearch = Ui::button("取消计算", "textButton");
    connect(cancelSearch, &QPushButton::clicked, this, &PlanningPanel::cancelRequested);
    side->addWidget(cancelSearch, 0, Qt::AlignLeft);
    buildPlayback(side);
    connect(from, &QComboBox::currentIndexChanged, this, &PlanningPanel::endpointsChanged);
    connect(to, &QComboBox::currentIndexChanged, this, &PlanningPanel::endpointsChanged);
}

void PlanningPanel::buildRouteInputs(QVBoxLayout *side) {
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
    // 阻断两次下拉框变化信号，交换完成后只触发一次输入更新。
    connect(swap, &QPushButton::clicked, this, [this] {
        QSignalBlocker a(from), b(to);
        int start = from->currentIndex();
        from->setCurrentIndex(to->currentIndex());
        to->setCurrentIndex(start);
        emit endpointsChanged();
    });
    group->addWidget(endpoints);
    auto *routes = new QFrame;
    routes->setObjectName("routeSelector");
    auto *segments = new QHBoxLayout(routes);
    segments->setSpacing(2);
    segments->setContentsMargins(3, 3, 3, 3);
    auto *conditions = new QButtonGroup(routes);
    const QString objectives[]{"最短里程", "最低危险", "最多补给"};
    for (int i = 0; i < 3; ++i) {
        auto *button = option[i] = Ui::button(objectives[i], "route");
        button->setFixedHeight(29);
        button->setCheckable(true);
        conditions->addButton(button, i);
        segments->addWidget(button, 1);
    }
    connect(conditions, &QButtonGroup::idClicked, this, [this](int id) { emit routeChanged(Mode(id)); });
    // 动态属性改变后重新应用局部样式，使分段控件与当前主题一致。
    auto syncSegmentTheme = [routes] {
        const bool dark = UiTheme::instance().dark();
        routes->setProperty("darkTheme", dark);
        routes->style()->unpolish(routes);
        routes->style()->polish(routes);
        for (auto *button : routes->findChildren<QPushButton *>()) {
            button->setProperty("darkTheme", dark);
            button->style()->unpolish(button);
            button->style()->polish(button);
        }
    };
    syncSegmentTheme();
    connect(&UiTheme::instance(), &UiTheme::changed, this, syncSegmentTheme);
    group->addWidget(routes);
    side->addWidget(inputs);
}

void PlanningPanel::buildMetrics(QVBoxLayout *side) {
    metrics = new QWidget;
    auto *numbers = new QGridLayout(metrics);
    numbers->setContentsMargins(0, 3, 0, 3);
    for (int i = 0; i < 3; ++i) {
        metricLabel[i] = Ui::label("", "muted");
        value[i] = Ui::label("", "optionValue");
        value[i]->setTextFormat(Qt::PlainText);
        value[i]->setWordWrap(true);
        value[i]->setAlignment(Qt::AlignCenter);
        numbers->addWidget(metricLabel[i], 0, i, Qt::AlignCenter);
        numbers->addWidget(value[i], 1, i);
    }
    side->addWidget(metrics);
}

// 不同任务复用同一组指标控件，多余列隐藏并取消占位。
void PlanningPanel::showMetrics(std::initializer_list<std::pair<QString, QString>> items) {
    auto *grid = static_cast<QGridLayout *>(metrics->layout());
    int i = 0;
    for (const auto &[label, text] : items) {
        metricLabel[i]->setText(label);
        value[i]->setText(text);
        ++i;
    }
    for (int j = 0; j < 3; ++j) {
        metricLabel[j]->setVisible(j < i);
        value[j]->setVisible(j < i);
        grid->setColumnStretch(j, j < i ? 1 : 0);
    }
    metrics->show();
}

void PlanningPanel::buildPlayback(QVBoxLayout *side) {
    player = new QWidget;
    auto *playback = new QGridLayout(player);
    playback->setContentsMargins(0, 0, 0, 0);
    method = Ui::label("", "muted");
    playback->addWidget(method, 0, 0, 1, 2);
    scrubber = new QSlider(Qt::Horizontal);
    scrubber->setAccessibleName("计算步骤");
    playback->addWidget(scrubber, 1, 0, 1, 2);
    play = Ui::button("回放", "primary");
    nextStep = Ui::button("单步执行");
    playback->addWidget(play, 2, 0);
    playback->addWidget(nextStep, 2, 1);
    side->addWidget(player);
    toggle = Ui::button("计算过程", "textButton");
    toggle->setCheckable(true);
    connect(&UiTheme::instance(), &UiTheme::changed, this, &PlanningPanel::updatePlaybackButton);
    side->addWidget(toggle, 0, Qt::AlignLeft);
    connect(toggle, &QPushButton::toggled, this, &PlanningPanel::playbackToggled);
    connect(scrubber, &QSlider::valueChanged, this, &PlanningPanel::frameRequested);
    connect(nextStep, &QPushButton::clicked, this, &PlanningPanel::stepRequested);
    connect(play, &QPushButton::clicked, this, &PlanningPanel::playRequested);
}

void PlanningPanel::updatePlaybackButton() {
    const bool comparing = shownMode == SiteMode, open = toggle->isChecked();
    toggle->setText(open ? "返回结果" : comparing ? "方案对比"
                                                  : "计算过程");
    toggle->setIcon(comparing || open ? QIcon() : Ui::lineIcon("play", UiTheme::instance().palette().textMuted));
}

void PlanningPanel::setEndpoint(bool start, int index) {
    (start ? from : to)->setCurrentIndex(index);
}

// 重建候选列表时保留有效选择；删除项及其后的下标相应调整。
void PlanningPanel::refreshRegions(const QStringList &names, int removed) {
    for (auto *combo : {from, to}) {
        const QSignalBlocker block(combo);
        int index = combo->currentIndex();
        if (removed >= 0 && index >= removed) index = index == removed ? -1 : index - 1;
        combo->clear();
        combo->addItems(names);
        combo->setCurrentIndex(index);
    }
}

void PlanningPanel::setCompact(bool compact) { railLayout->setSpacing(compact ? 5 : 10); }

void PlanningPanel::showView(Mode mode, bool empty, bool busy, bool canPlayback, bool playing) {
    shownMode = mode;
    const bool comparing = mode == SiteMode;
    emptyAction->setVisible(empty);
    inputs->setVisible(!empty && mode <= Supply && !playbackOpen());
    cancelSearch->setVisible(busy);
    if (mode <= Supply) option[mode]->setChecked(true);
    updatePlaybackButton();
    toggle->setVisible(canPlayback);
    player->setVisible(canPlayback && playbackOpen());
    scrubber->setAccessibleName(comparing ? "候选方案" : "计算步骤");
    nextStep->setText(comparing ? "下一方案" : "单步执行");
    setPlaying(playing);
}

void PlanningPanel::clearResult() {
    metrics->hide();
    summary->hide();
}

void PlanningPanel::showNotice(const QString &text) {
    summary->setText(text);
    summary->setVisible(!text.isEmpty());
}

void PlanningPanel::showError(const QString &text) {
    message->setText(text);
    message->setVisible(!text.isEmpty());
}

void PlanningPanel::resetPlayback() {
    const QSignalBlocker block(toggle);
    toggle->setChecked(false);
    player->hide();
}

void PlanningPanel::setPlaying(bool playing) {
    play->setText(playing ? "暂停" : shownMode == SiteMode ? "自动切换"
                                                           : "回放");
}

// 程序更新进度条时阻断信号，避免再次触发当前帧的计算显示。
void PlanningPanel::showFrame(int index, int count, const QString &text) {
    const QSignalBlocker block(scrubber);
    scrubber->setRange(0, count - 1);
    scrubber->setValue(index);
    method->setText(text);
}
