#pragma once
#include "storage/Store.h"
#include <QtWidgets>

enum Kind { Regions, Roads, Users, Logs };

bool editRecord(QWidget *parent, Store &db, Kind kind, int row);

class ManagementPage : public QWidget {
    Q_OBJECT
    Store &db;
    Kind kind;
    QLabel *countLabel;
    QPushButton *addButton, *editButton, *removeButton;
    QTableWidget *table;
    QStackedWidget *content;
    QList<int> userIndexes;

    int recordIndex(int row) const;
    void removeCurrent();

  signals:
    void changed();

  public slots:
    void refresh();

  public:
    ManagementPage(Store &, Kind, QWidget *parent = nullptr);
};
