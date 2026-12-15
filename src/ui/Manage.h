#pragma once
#include "storage/Store.h"
#include <QtWidgets>

enum Kind { Regions, Roads, Users, Logs };

bool editRecord(QWidget *parent, Store &db, Kind kind, int row);

class ManagementPage : public QWidget {
    Q_OBJECT
    Store &db;
    Kind kind;
    QLabel *countLabel, *emptyTitle;
    QPushButton *addButton, *editButton, *removeButton;
    QLineEdit *searchField = nullptr;
    QComboBox *accountFilter = nullptr;
    QTableWidget *table;
    QStackedWidget *content;
    QList<int> userIndexes, logIndexes;

    int recordIndex(int row) const;
    int rowForRecord(int record) const;
    void selectRecord(int record);
    void removeCurrent();

  signals:
    void changed();

  public slots:
    void refresh();

  public:
    ManagementPage(Store &, Kind, QWidget *parent = nullptr);
};
