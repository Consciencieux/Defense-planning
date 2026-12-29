#pragma once
#include "storage/Store.h"
#include <QtWidgets>

enum Kind { Users,
            Logs };

// 研究员账号与日志管理共用表格、检索、编辑入口及空状态。
class ManagementPage : public QWidget {
    Q_OBJECT
    Store &db;
    Kind kind;
    QLabel *emptyTitle;
    QPushButton *editButton, *removeButton;
    QLineEdit *searchField = nullptr;
    QComboBox *accountFilter = nullptr;
    QTableWidget *table;
    QStackedWidget *content;
    bool editUser(int row);
    bool editLog(int row);

    QHBoxLayout *buildToolbar();
    QWidget *buildTable();
    void bindActions();
    void refreshTable(int selected);
    int selectedRecord() const;
    void updateActions();
    void removeCurrent();

signals:
    void changed();

public slots:
    void refresh();

public:
    ManagementPage(Store &, Kind, QWidget *parent = nullptr);
};
