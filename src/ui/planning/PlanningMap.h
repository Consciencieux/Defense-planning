#pragma once
#include "algorithms/Plan.h"
#include "map/Atlas.h"
#include <QtWidgets>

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
