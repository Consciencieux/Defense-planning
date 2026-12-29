#pragma once
#include "structures/Graph.h"
#include <QPointF>
#include <QString>
#include <QStringList>

struct User {
    QString id, name, gender, home, salt, hash;
    int age = 20;
    bool admin = false;
};

struct LogEntry {
    QString time, account, event;
};

struct PathMetrics {
    long long length = 0, risk = 0, supply = 0;
};

enum Mode { Distance,
            Risk,
            Supply,
            Network,
            SiteMode };

// 表单输入错误由界面在字段旁显示；存档错误仍由统一保存提示负责。
struct EditResult {
    QString error;
    bool inputError = false;
    bool ok() const { return error.isEmpty(); }
};

// 课设业务数据由本类统一持有，界面只读数据，通过业务函数执行修改。
class Records {
    Graph graphData;
    SeqList<User> userData;
    SeqList<LogEntry> logData;
    QByteArray savedFile; // 最近一次成功读写的存档，用于失败恢复
    QString account;
    bool admin = false;
    bool researcher() const { return !account.isEmpty() && !admin; }
    bool read(const QByteArray &bytes, bool fresh);                   // 从 JSON 重建业务数据；fresh 时创建初始账号。
    static void setPassword(User &, const QString &password);         // 生成随机盐和密码摘要。
    QString save(const QString &event = {});                          // 追加可选日志并保存，失败时恢复最近成功存档。
    QString userError(const User &user, int except = -1) const;       // 校验账号资料，except 排除正在编辑的记录。
    QString regionError(const Region &region, int except = -1) const; // 校验地域资料，except 排除正在编辑的顶点。

public:
    bool demo = false; // 演示环境的修改只保存在内存中
    const QString &accountName() const { return account; }
    bool isAdmin() const { return admin; }

    // 返回只读引用，避免绕过业务校验和存档操作。
    const Graph &graph() const { return graphData; }
    const SeqList<User> &users() const { return userData; }
    const SeqList<LogEntry> &logs() const { return logData; }

    QString login(const QString &id, const QString &password); // 验证密码并建立会话，返回空字符串表示成功。
    QString loginDemo(bool administrator);                     // 按指定角色进入独立的演示环境。
    QString logout();                                          // 记录退出并清除当前会话。

    int findUser(const QString &id, int except = -1) const;                              // 查找账号下标，跳过 except，未找到返回 -1。
    SeqList<int> searchUsers(const QString &key = {}) const;                             // 按账号、姓名或籍贯检索研究员，返回原表下标。
    SeqList<int> searchLogs(const QString &key = {}, const QString &account = {}) const; // 按关键词及账号筛选日志，返回原表下标。
    QStringList logAccounts() const;                                                     // 提取日志中出现过的账号，去除重复项。
    EditResult saveUser(int row, User user, const QString &password);                    // 新增（row < 0）或编辑研究员，编辑时空密码表示不变。
    QString removeUser(int row);                                                         // 删除指定研究员并保存，管理员账号不可删除。
    QString editLog(int row, const QString &event);                                      // 修改指定日志的操作内容，不新增日志。
    QString removeLog(int row);                                                          // 删除指定日志，不新增日志。

    SeqList<Road> roadsInOrder() const; // 按录入次序提取无重复道路表。
    QString name(int u) const { return QString::fromStdString(graphData.region(u).name); }
    QPointF position(int u) const { return {graphData.region(u).x, graphData.region(u).y}; }
    QString roadName(const Road &r) const { return name(r.a) + " 至 " + name(r.b); }
    int findRegion(const QString &name, int except = -1) const;                     // 按地名查找顶点下标，跳过 except，未找到返回 -1。
    QString roadSearchText(const Road &r) const;                                    // 生成兼容两种端点顺序的检索文字。
    SeqList<int> searchRegions(const QString &key) const;                           // 按地名检索，返回匹配的顶点下标。
    SeqList<int> searchRoads(const SeqList<Road> &roads, const QString &key) const; // 检索道路，返回输入道路表中的匹配下标。
    EditResult saveRegion(int row, const Region &region);                           // 新增（row < 0）或修改地域资料。
    QString removeRegion(int row);                                                  // 删除地域及其关联边，记录并保存。
    EditResult saveRoad(const Road &road, const Road *original = nullptr);          // original 为空则新增，否则替换原道路。
    QString removeRoad(const Road &road);                                           // 删除指定道路，记录并保存。
    QString moveRegion(int node, QPointF point);                                    // 更新地域显示坐标，不修改邻接关系。

    bool validRouteInput(int from, int to) const;                      // 检查两个端点是否有效且不同。
    bool validSiteInput(const SeqList<int> &sites) const;              // 检查是否至少有两个有效且互异的候选下标。
    PathMetrics pathMetrics(const SeqList<int> &vertices) const;       // 汇总已有路径的里程、危险值及补给。
    QString recordRoute(Mode mode, int from, int to, long long value); // 将路径查询结果写入操作日志。
    QString recordNetwork(long long value);                            // 记录道路建设结果。
    QString recordSites(const SeqList<int> &sites, long long value);   // 记录候选方案结果。

    static bool matches(QStringView text, QStringView key); // BF 子串匹配，忽略大小写；空关键词匹配所有文字。
    QString load();                                         // 读取初始数据或已有存档，返回空字符串表示成功。
};
