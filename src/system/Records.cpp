#include "Records.h"
#include <QPasswordDigestor>
#include <QUuid>

// 输出地图和文件时只取正向结点，按录入次序做直接插入排序。
SeqList<Road> Records::roadsInOrder() const {
    SeqList<Road> roads;
    for (int u = 0; u < graphData.vertexCount(); ++u) {
        for (const EdgeNode *p = graphData.first(u); p; p = p->next) {
            if (!p->forward) continue;
            int pos = roads.size();
            while (pos > 0 && roads[pos - 1].order > p->order) --pos;
            roads.insert(pos, {u, p->adjvex, p->length, p->risk, p->order});
        }
    }
    return roads;
}

// BF 串匹配。逐个尝试起点，失配后从下一个起点重新比较。
bool Records::matches(QStringView text, QStringView key) {
    if (key.isEmpty()) return true;
    const QString s = text.toString().toCaseFolded(), t = key.toString().toCaseFolded();
    for (qsizetype i = 0; i + t.size() <= s.size(); ++i) {
        qsizetype j = 0;
        while (j < t.size() && s[i + j] == t[j]) ++j;
        if (j == t.size()) return true;
    }
    return false;
}

// 由密码和随机盐计算校验摘要，存档不保存明文密码。
static QString digest(const QString &password, const QString &salt) {
    return QString::fromLatin1(QPasswordDigestor::deriveKeyPbkdf2(
                                   QCryptographicHash::Sha256, password.toUtf8(), salt.toUtf8(), 120000, 32)
                                   .toHex());
}

void Records::setPassword(User &user, const QString &password) {
    user.salt = QUuid::createUuid().toString();
    user.hash = digest(password, user.salt);
}

// 校验账号后建立会话；登录日志保存失败时撤销本次登录。
QString Records::login(const QString &id, const QString &password) {
    int row = findUser(id);
    if (row < 0 || digest(password, userData[row].salt) != userData[row].hash)
        return "账号或密码有误，请重新输入。";
    account = id;
    admin = userData[row].admin;
    QString error = save("登录");
    if (!error.isEmpty()) {
        account.clear();
        admin = false;
    }
    return error;
}

// 演示入口直接选择角色，与正式账号的密码登录相互独立。
QString Records::loginDemo(bool administrator) {
    if (!demo) return "只能在演示环境使用。";
    account = administrator ? "演示管理员" : "演示研究员";
    admin = administrator;
    return save("登录");
}

QString Records::logout() {
    if (account.isEmpty()) return {};
    QString error = save("退出登录");
    account.clear();
    admin = false;
    return error;
}

// 顺序查找账号；编辑时跳过当前记录，以便检查是否与其他账号重名。
int Records::findUser(const QString &id, int except) const {
    for (int i = 0; i < userData.size(); ++i)
        if (i != except && userData[i].id == id) return i;
    return -1;
}

// 返回原顺序表的下标而非复制记录；管理员账号不进入研究员列表。
SeqList<int> Records::searchUsers(const QString &key) const {
    SeqList<int> result;
    for (int i = 0; i < userData.size(); ++i) {
        const User &u = userData[i];
        if (!u.admin && (matches(u.id, key) || matches(u.name, key) || matches(u.home, key)))
            result.append(i);
    }
    return result;
}

// 先按账号限制范围，再匹配时间、账号和操作内容，保留原日志下标。
SeqList<int> Records::searchLogs(const QString &key, const QString &who) const {
    SeqList<int> result;
    for (int i = 0; i < logData.size(); ++i) {
        const LogEntry &l = logData[i];
        if ((who.isEmpty() || l.account == who) &&
            (matches(l.time, key) || matches(l.account, key) || matches(l.event, key)))
            result.append(i);
    }
    return result;
}

QStringList Records::logAccounts() const {
    QStringList result;
    for (int i = 0; i < logData.size(); ++i)
        if (!result.contains(logData[i].account)) result.append(logData[i].account);
    return result;
}

// 文件读取与账号编辑使用同一套资料约束。
QString Records::userError(const User &user, int except) const {
    if (user.id.trimmed().isEmpty() || user.name.trimmed().isEmpty() || user.home.trimmed().isEmpty())
        return "请输入完整的研究员资料。";
    if (user.id != user.id.trimmed()) return "账号首尾不能有空白字符。";
    if (user.age < 1 || user.age > 150) return "年龄无效。";
    if (findUser(user.id, except) >= 0) return "该账号已存在。";
    return {};
}

// row 为负数时新增研究员；编辑时留空密码便保留原有盐和摘要。
EditResult Records::saveUser(int row, User user, const QString &password) {
    if (account.isEmpty() || !admin) return {"只有管理员可以管理研究员。"};
    bool create = row < 0;
    if (!create && (row >= userData.size() || userData[row].admin))
        return {"无效的研究员账号。"};
    if (auto error = userError(user, row); !error.isEmpty()) return {error, true};
    if (create && password.isEmpty()) return {"请输入密码。", true};
    user.admin = false;
    if (!password.isEmpty())
        setPassword(user, password);
    else {
        user.salt = userData[row].salt;
        user.hash = userData[row].hash;
    }
    if (create)
        userData.append(user);
    else
        userData[row] = user;
    return {save((create ? "新增研究员 " : "编辑研究员 ") + user.id)};
}

QString Records::removeUser(int row) {
    if (account.isEmpty() || !admin || row < 0 || row >= userData.size() || userData[row].admin)
        return "无效的研究员账号或权限不足。";
    const User &user = userData[row];
    QString event = "删除研究员 " + user.name + "（" + user.id + "）";
    userData.remove(row);
    return save(event);
}

// 编辑、删除日志只修改已有记录，不为日志管理操作再追加一条日志。
QString Records::editLog(int row, const QString &event) {
    if (account.isEmpty() || !admin || row < 0 || row >= logData.size()) return "无效的日志或权限不足。";
    if (event.trimmed().isEmpty()) return "请输入操作记录。";
    logData[row].event = event;
    return save();
}

QString Records::removeLog(int row) {
    if (account.isEmpty() || !admin || row < 0 || row >= logData.size()) return "无效的日志或权限不足。";
    logData.remove(row);
    return save();
}

int Records::findRegion(const QString &title, int except) const {
    for (int i = 0; i < graphData.vertexCount(); ++i)
        if (i != except && name(i) == title) return i;
    return -1;
}

// 检索词兼容无向道路的两个端点顺序，展示名称仍按录入方向组织。
QString Records::roadSearchText(const Road &r) const {
    const QString a = name(r.a), b = name(r.b);
    return a + "至" + b + " " + b + "至" + a + " " + a + " " + b + " " + b + " " + a;
}

// 地名唯一性和补给约束同时适用于新增、编辑及文件读取。
QString Records::regionError(const Region &region, int except) const {
    const QString title = QString::fromStdString(region.name);
    if (title.isEmpty() || title != title.trimmed() || region.supply < 0) return "地域信息无效。";
    if (findRegion(title, except) >= 0) return "该地名已存在。";
    return {};
}

SeqList<int> Records::searchRegions(const QString &key) const {
    SeqList<int> result;
    for (int i = 0; i < graphData.vertexCount(); ++i)
        if (matches(name(i), key)) result.append(i);
    return result;
}

SeqList<int> Records::searchRoads(const SeqList<Road> &roads, const QString &key) const {
    SeqList<int> result;
    for (int i = 0; i < roads.size(); ++i)
        if (matches(roadSearchText(roads[i]), key)) result.append(i);
    return result;
}

// 地域维护不直接操作边结点，图类负责顶点及关联边的结构变更。
EditResult Records::saveRegion(int row, const Region &region) {
    if (!researcher()) return {"只有研究员可以管理地域。"};
    if (auto error = regionError(region, row); !error.isEmpty()) return {error, true};
    const QString title = QString::fromStdString(region.name);
    if (row < 0)
        graphData.insertVertex(region);
    else if (!graphData.updateVertex(row, region))
        return {"地域不存在。"};
    return {save((row < 0 ? "新增地域 " : "编辑地域 ") + title)};
}

QString Records::removeRegion(int row) {
    if (!researcher() || !graphData.valid(row)) return "无效的地域或权限不足。";
    QString event = "删除地域 " + name(row);
    graphData.removeVertex(row);
    return save(event);
}

// original 指向原道路记录时执行修改，否则执行新增；图类统一检查边约束。
EditResult Records::saveRoad(const Road &road, const Road *original) {
    if (!researcher()) return {"只有研究员可以管理道路。"};
    bool ok = original ? graphData.updateEdge(original->a, original->b, road) : graphData.insertEdge(road);
    if (!ok) return {"道路信息无效或已存在。", true};
    return {save((original ? "编辑道路 " : "新增道路 ") + roadName(road))};
}

QString Records::removeRoad(const Road &road) {
    if (!researcher() || !graphData.valid(road.a) || !graphData.valid(road.b))
        return "无效的道路或权限不足。";
    QString event = "删除道路 " + roadName(road);
    if (!graphData.removeEdge(road.a, road.b)) return "道路不存在。";
    return save(event);
}

// 地图位置只是地域资料，修改坐标不会改变原有道路权值和连接关系。
QString Records::moveRegion(int node, QPointF point) {
    if (!researcher() || !graphData.valid(node)) return "无效的地域或权限不足。";
    Region region = graphData.region(node);
    region.x = point.x();
    region.y = point.y();
    graphData.updateVertex(node, region);
    return save("移动地域 " + name(node));
}

// 课设的查询输入约束独立于控件及算法本身的适用范围。
bool Records::validRouteInput(int from, int to) const {
    return graphData.valid(from) && graphData.valid(to) && from != to;
}

bool Records::validSiteInput(const SeqList<int> &sites) const {
    if (sites.size() < 2) return false;
    for (int i = 0; i < sites.size(); ++i) {
        if (!graphData.valid(sites[i])) return false;
        for (int j = 0; j < i; ++j)
            if (sites[j] == sites[i]) return false;
    }
    return true;
}

// 读取结果的顶点序列计算各项展示数值，不改变图或原有计算结果。
PathMetrics Records::pathMetrics(const SeqList<int> &vertices) const {
    PathMetrics totals;
    if (vertices.empty() || !graphData.valid(vertices[0])) return totals;
    totals.supply = graphData.region(vertices[0]).supply;
    for (int i = 1; i < vertices.size(); ++i) {
        const EdgeNode *edge = graphData.findEdge(vertices[i - 1], vertices[i]);
        if (!edge) return {};
        totals.length += edge->length;
        totals.risk += edge->risk;
        totals.supply += graphData.region(vertices[i]).supply;
    }
    return totals;
}

QString Records::recordRoute(Mode mode, int from, int to, long long value) {
    if (!researcher() || mode < Distance || mode > Supply ||
        !validRouteInput(from, to)) return "无效的查询记录或权限不足。";
    const QString objectives[]{"最短里程", "最低危险", "最多补给"};
    const QString units[]{" 里", "", " 份"};
    return save(name(from) + " → " + name(to) + "：" + objectives[mode] + " " +
                QString::number(value) + units[mode]);
}

QString Records::recordNetwork(long long value) {
    if (!researcher()) return "权限不足。";
    return save("建设总里程 " + QString::number(value) + " 里");
}

QString Records::recordSites(const SeqList<int> &sites, long long value) {
    if (!researcher()) return "权限不足。";
    if (sites.empty()) return "无效的候选地记录。";
    QStringList names;
    for (int i = 0; i < sites.size(); ++i) {
        if (!graphData.valid(sites[i])) return "无效的候选地记录。";
        names.append(name(sites[i]));
    }
    return save("推荐营址：" + names.join("、") + "，距离总和 " + QString::number(value) + " 里");
}
