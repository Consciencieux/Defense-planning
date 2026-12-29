#include "PlanningMap.h"
#include "ui/Workspace.h"
#include <iterator>

PlanningMap::PlanningMap(Records &store, QWidget *parent) : QWidget(parent), db(store) {
    atlas = new Atlas(store, this);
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
    mapDisplay = Ui::button("路网", "iconButton");
    mapDisplay->setObjectName("mapDisplay");
    mapDisplay->setFixedSize(108, 30);
    mapDisplay->setAccessibleName("地图图层");
    Ui::glyph(mapDisplay, "layers");
    auto *menu = new QMenu(mapDisplay);
    auto *layersGroup = new QActionGroup(menu);
    const QString labels[]{"路网", "里程", "危险值", "补给"};
    for (int i = 0; i < std::size(labels); ++i) {
        auto *action = layerOptions[i] = menu->addAction(labels[i]);
        layersGroup->addAction(action);
        action->setCheckable(true);
        action->setChecked(i == 0);
        connect(action, &QAction::triggered, this, [this, i] {
            manualLayer = true;
            setLayer(i);
        });
    }
    mapDisplay->setMenu(menu);
    layers->addWidget(mapDisplay);
    buildZoom(bar(zoomBar, true));
    auto *hint = bar(hintCard);
    mapHint = Ui::label();
    mapHint->setMargin(6);
    hint->addWidget(mapHint);
    auto *cancelRoad = Ui::button("取消", "textButton");
    hint->addWidget(cancelRoad);
    connect(cancelRoad, &QPushButton::clicked, this, &PlanningMap::cancelRequested);
    hintCard->hide();
}

// 按钮文本、菜单选中状态与 Atlas 图层通过同一入口同步。
void PlanningMap::setLayer(int layer) {
    layerOptions[layer]->setChecked(true);
    mapDisplay->setText(layerOptions[layer]->text());
    atlas->setLayer(layer);
}

void PlanningMap::follow(Mode mode) {
    manualLayer = false;
    switch (mode) {
    case Risk:
        setLayer(2);
        break;
    case Supply:
        setLayer(3);
        break;
    default:
        setLayer(1);
        break;
    }
}

void PlanningMap::followIfAutomatic(Mode mode) {
    if (!manualLayer) follow(mode);
}

void PlanningMap::buildSearch(QBoxLayout *layers) {
    mapSearch = new QLineEdit;
    mapSearch->setObjectName("mapSearch");
    mapSearch->setAccessibleName("搜索地域或道路");
    mapSearch->setPlaceholderText("搜索地域或道路");
    mapSearch->setFixedSize(184, 30);
    mapSearch->setClearButtonEnabled(true);
    searchModel = new QStandardItemModel(mapSearch);
    auto *completer = new QCompleter(searchModel, mapSearch);
    completer->setCaseSensitivity(Qt::CaseInsensitive);
    // 文本变化（含清空）时先顺序筛选，补全控件只负责显示和选择匹配项。
    connect(mapSearch, &QLineEdit::textChanged, this, &PlanningMap::refreshSearch);
    completer->setCompletionMode(QCompleter::UnfilteredPopupCompletion);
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
                emit searchSelected(index, road);
            });
    layers->addWidget(mapSearch);
    Ui::focusSearch(this, mapSearch);
}

void PlanningMap::buildZoom(QBoxLayout *zoom) {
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

void PlanningMap::resizeEvent(QResizeEvent *) {
    atlas->setGeometry(rect());
    for (auto *bar : {tools, zoomBar, hintCard})
        bar->adjustSize();
    tools->move(width() - tools->width() - 18, 18);
    zoomBar->move(width() - zoomBar->width() - 18, height() - zoomBar->height() - 18);
    hintCard->move(370, 18);
}

// 搜索模型分别保存显示名称、实际数组下标、对象类型及检索关键词。
void PlanningMap::refreshSearch() {
    searchModel->clear();
    const QString key = mapSearch->text();
    auto add = [this](const QString &name, int index, bool road, const QString &keywords) {
        auto *item = new QStandardItem(name);
        item->setData(index, Qt::UserRole);
        item->setData(road, Qt::UserRole + 1);
        item->setData(keywords, Qt::UserRole + 2);
        searchModel->appendRow(item);
    };
    const auto regions = db.searchRegions(key);
    for (int j = 0; j < regions.size(); ++j) {
        int i = regions[j];
        const QString name = db.name(i);
        add(name, i, false, name);
    }
    const auto &roads = atlas->roads();
    const auto matches = db.searchRoads(roads, key);
    for (int j = 0; j < matches.size(); ++j) {
        int i = matches[j];
        const auto &edge = roads[i];
        add(db.roadName(edge), i, true, db.roadSearchText(edge));
    }
}

bool PlanningMap::clearFocusedSearch() {
    if (!mapSearch->hasFocus() || mapSearch->text().isEmpty()) return false;
    mapSearch->clear();
    atlas->setFocus();
    return true;
}

void PlanningMap::setHint(const QString &text, bool visible) {
    mapHint->setText(text);
    mapHint->setVisible(!text.isEmpty());
    hintCard->setVisible(visible);
    hintCard->adjustSize();
}
