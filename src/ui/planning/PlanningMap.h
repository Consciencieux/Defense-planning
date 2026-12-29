#pragma once
#include "algorithms/Plan.h"
#include "map/Atlas.h"
#include <QtWidgets>

// 承载 Atlas 及浮置搜索、图层、缩放和编辑提示控件。
class PlanningMap : public QWidget {
    Q_OBJECT
    const Store &db;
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
    void setLayer(int);
    void resizeEvent(QResizeEvent *) override;

public:
    explicit PlanningMap(Store &, QWidget *parent = nullptr);
    Atlas *view() const { return atlas; }
    void follow(Mode mode);
    void followIfAutomatic(Mode mode);
    void refreshSearch();
    bool clearFocusedSearch();
    void setHint(const QString &, bool visible);

signals:
    void searchSelected(int index, bool road);
    void cancelRequested();
};
