#include "Editor.h"
#include "Planning.h"

bool PlanningPage::editRegion(int row, QPointF location) {
    const bool create = row < 0;
    Editor dialog(this, create ? "新增地域" : "编辑地域");
    auto *name = dialog.field("地名", create ? QString() : db.name(row));
    auto *supply = dialog.number("补给（份）", create ? 0 : db.graph.regions[row].supply, 0);
    connect(dialog.save, &QPushButton::clicked, &dialog, [&] {
        const QString item = name->text().trimmed();
        if (item.isEmpty()) return dialog.fail(name, "请输入地名。");
        for (int i = 0; i < db.graph.regions.size(); ++i)
            if (i != row && db.name(i) == item) return dialog.fail(name, "该地名已存在。");
        const auto bytes = item.toUtf8();
        Region region{bytes.constData(), supply->value(), int(bytes.size())};
        if (saved(&dialog, db.saveRegion(row, std::move(region), location, dialog.description(item)))) dialog.accept();
    });
    return dialog.exec() == QDialog::Accepted;
}

bool PlanningPage::editRoad(int row, int first, int second) {
    const bool create = row < 0;
    Editor dialog(this, create ? "新增道路" : "编辑道路");
    Array<QString> names;
    for (int i = 0; i < db.positions.size(); ++i)
        names.push_back(db.name(i));
    auto road = create ? Road{first, second, 1, 0} : db.graph.roads[row];
    auto *a = dialog.combo("起点", names, road.a), *b = dialog.combo("终点", names, road.b);
    auto *length = dialog.number("里程（里）", road.length, 1), *risk = dialog.number("危险值", road.risk, 0);
    connect(dialog.save, &QPushButton::clicked, &dialog, [&] {
        Road value{a->currentIndex(), b->currentIndex(), length->value(), risk->value()};
        if (value.a < 0 || value.b < 0 || value.a == value.b) return dialog.fail(b, "道路两端必须选择不同地域。");
        if (db.graph.findRoad(value.a, value.b, row) >= 0)
            return dialog.fail(b, "这两个地域之间已有道路。");
        const QString item = db.roadName(value);
        if (saved(&dialog, db.saveRoad(row, value, dialog.description(item)))) dialog.accept();
    });
    return dialog.exec() == QDialog::Accepted;
}

bool PlanningPage::removeMapRecord(int node, int road) {
    const QString type = node >= 0 ? "地域" : "道路";
    const QString name = node >= 0 ? db.name(node) : db.roadName(db.graph.roads[road]);
    const int count = node >= 0 ? db.graph.adj[node].size() : 0;
    QString message = "删除" + type + "“" + name + "”？";
    if (count) message += QString("\n同时删除相连的 %1 条道路。").arg(count);
    if (!confirmDelete(this, message)) return false;
    const QString event = "删除" + type + " " + name;
    return saved(this, node >= 0 ? db.removeRegion(node, event) : db.removeRoad(road, event));
}

void PlanningPage::bindEditing() {
    auto *undo = new QShortcut(QKeySequence::Undo, this);
    connect(undo, &QShortcut::activated, this, [this] {
        if (!cursor) return;
        const auto &move = moves[cursor - 1];
        if (moveRegion(move.node, move.before)) --cursor;
    });
    auto *redo = new QShortcut(QKeySequence::Redo, this);
    connect(redo, &QShortcut::activated, this, [this] {
        if (cursor == moves.size()) return;
        const auto &move = moves[cursor];
        if (moveRegion(move.node, move.after)) ++cursor;
    });
    connect(atlas, &Atlas::place, this, &PlanningPage::placeAt);
    connect(atlas, &Atlas::context, this, &PlanningPage::mapMenu);
}

void PlanningPage::finishRoad(int index) {
    int source = atlas->source;
    if (source == index) return setMapHint("请选择另一个地域");
    if (db.graph.findRoad(source, index) >= 0) return setMapHint("两地已有道路，请选择其他地域");
    cancelConnection();
    if (editRoad(-1, source, index)) resetMap();
}

void PlanningPage::setMapHint(const QString &text) {
    mapHint->setText(text);
    mapHint->setVisible(!text.isEmpty());
    hintCard->setVisible(connecting());
    hintCard->adjustSize();
}

void PlanningPage::cancelConnection() {
    moving = -1;
    atlas->placing = false;
    atlas->viewport()->unsetCursor();
    atlas->source = -1;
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
    if (task() == 2 && node >= 0 && candidates[node] && answers[Site].vertex >= 0) {
        menu.addAction("查看此处设营方案", this, [this, node] { compareSite(node); });
        menu.addSeparator();
    }
    if (node < 0 && road < 0) {
        auto *add = menu.addAction("新增地域");
        if (menu.exec(global) != add) return;
        placeAt(point);
        return;
    }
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
    if (action == move)
        beginPlace(node);
    else if (action == link)
        connectFrom(node);
    else if (action == edit) {
        if (node >= 0 ? editRegion(node) : editRoad(road)) resetMap();
    } else if (action == remove && removeMapRecord(node, road))
        resetMap(node);
}

void PlanningPage::connectFrom(int node) {
    cancelConnection();
    atlas->source = node;
    setMapHint("");
    atlas->viewport()->update();
}

void PlanningPage::beginPlace(int node) {
    cancelConnection();
    moving = node;
    atlas->placing = true;
    atlas->viewport()->setCursor(Qt::CrossCursor);
    setMapHint(node >= 0 ? "选择新位置" : "在地图上选点");
}

bool PlanningPage::moveRegion(int node, QPointF target) {
    if (!saved(atlas, db.moveRegion(node, target))) return false;
    atlas->viewport()->update();
    return true;
}

void PlanningPage::placeAt(QPointF point) {
    const auto bounds = Atlas::layoutBounds().adjusted(46, 28, -46, -28);
    QPointF location(qBound(bounds.left(), point.x(), bounds.right()),
                     qBound(bounds.top(), point.y(), bounds.bottom()));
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
        const QPointF before = db.positions[node];
        if (location == before || !moveRegion(node, location)) return;
        while (moves.size() > cursor) moves.pop_back();
        moves.push_back({node, before, location});
        ++cursor;
    } else if (editRegion(-1, location)) {
        resetMap();
    }
}
