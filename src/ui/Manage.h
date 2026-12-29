#pragma once
#include "system/Records.h"
#include <QtWidgets>

enum Kind { Users,
            Logs };

// 研究员账号与日志管理共用表格、检索、编辑入口及空状态。
class ManagementPage : public QWidget {
    Q_OBJECT
    Records &db;
    Kind kind;
    QLabel *emptyTitle;
    QPushButton *editButton, *removeButton;
    QLineEdit *searchField = nullptr;
    QComboBox *accountFilter = nullptr;
    QTableWidget *table;
    QStackedWidget *content;
    bool editUser(int row); // 打开研究员编辑表单，row < 0 表示新增。
    bool editLog(int row);  // 打开日志编辑表单，成功保存时返回 true。

    QHBoxLayout *buildToolbar();
    QWidget *buildTable();
    void bindActions();
    void refreshTable(int selected); // 根据检索条件更新表格并恢复指定记录的选中状态。
    int selectedRecord() const;      // 返回选中项在原表中的下标，未选中返回 -1。
    void updateActions();            // 依据当前选中项更新编辑和删除入口。
    void removeCurrent();            // 确认后删除当前选中的记录。

signals:
    void changed();

public slots:
    void refresh();

public:
    ManagementPage(Records &, Kind, QWidget *parent = nullptr);
};
