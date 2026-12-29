#pragma once
#include "system/Records.h"
#include "ui/map/Atlas.h"
#include <QtWidgets>

// 承载 Atlas 及浮置搜索、图层、缩放和编辑提示控件。
class PlanningMap : public QWidget {
    Q_OBJECT
    const Records &db;
    Atlas *atlas;
    QWidget *tools, *zoomBar, *hintCard;
    QPushButton *mapDisplay;
    QAction *layerOptions[4]{};
    QLabel *mapHint;
    QLineEdit *mapSearch;
    QStandardItemModel *searchModel;
    // 手动选择图层后暂时停止自动跟随任务，直到明确切换任务或条件。
    bool manualLayer = false;

    void buildSearch(QBoxLayout *);
    void buildZoom(QBoxLayout *);
    void setLayer(int); // 同步图层菜单、按钮及地图显示。
    void resizeEvent(QResizeEvent *) override;

public:
    explicit PlanningMap(Records &, QWidget *parent = nullptr);
    Atlas *view() const { return atlas; }
    void follow(Mode mode);                      // 恢复任务联动，并选择任务对应图层。
    void followIfAutomatic(Mode mode);           // 仅在未手动选图层时随任务切换。
    void refreshSearch();                        // 按当前关键词重建搜索结果模型。
    bool clearFocusedSearch();                   // 仅清空已聚焦且非空的搜索框，成功时返回 true。
    void setHint(const QString &, bool visible); // 更新地图编辑提示及其可见性。

signals:
    void searchSelected(int index, bool road);
    void cancelRequested();
};
