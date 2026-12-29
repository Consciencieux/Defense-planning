# 系统设计

## 模块构成与依赖

系统分为教材基础层、课设业务层和图形界面层。界面层依赖业务层和算法模块；业务层与算法模块均依赖数据结构，不反向依赖界面。

- [数据结构](../src/structures)和[算法](../src/algorithms)可以脱离 Qt 独立编译。四种算法都从邻接表读取路网。
- [Records](../src/system/Records.h) 持有一张图、用户顺序表和日志顺序表，提供登录、账号、日志及图数据管理的业务入口。界面通过只读接口查看数据，修改由 Records 校验并保存。
- [界面](../src/ui)负责收集输入和呈现结果。PlanningPage 调用业务及算法函数，保留当前任务的结果和回放步骤；地图仅负责绘制和交互。

## 业务能力登记

| 业务能力 | 功能范围 | 访问角色 | 实现入口 |
| --- | --- | --- | --- |
| 身份与会话 | 登录、演示入口、退出 | 研究员、管理员 | Records::login、loginDemo、logout |
| 外观 | 主题切换 | 研究员、管理员 | UiTheme |
| 地图浏览 | 地域及道路搜索、定位、缩放、图层切换 | 研究员 | Records::searchRegions、searchRoads；PlanningMap、Atlas |
| 图数据维护 | 地域和道路增删改、坐标移动 | 研究员 | Records::saveRegion、removeRegion、moveRegion、saveRoad、removeRoad |
| 规划计算 | 路径查询、道路建设、军营选址 | 研究员 | Dijkstra、MaxSupply、Kruskal、Floyd |
| 结果演示 | 计算回放、候选方案对比 | 研究员 | PlanningPage、PlanningPanel |
| 账号管理 | 研究员账号增删改、密码重置 | 管理员 | Records::searchUsers、saveUser、removeUser |
| 日志管理 | 日志查询、筛选、编辑、删除 | 管理员 | Records::searchLogs、editLog、removeLog |

`User::admin` 保存角色属性，`Records::login()` 校验身份并设置当前角色。Window 按角色创建对应工作区，Records 在修改入口校验角色与输入，再修改图或顺序表；需要记录操作时追加日志，由保存函数统一写入。编辑或删除日志本身不新增日志。课设查询的输入条件由 Records 检查，PlanningPage 直接调用教材算法并负责未选齐输入、回放和日志触发等交互状态。计算回放仅在演示模式记录，候选方案对比在正式与演示模式均可用。具体操作见[使用手册](USAGE.md)。

## 界面设计

研究员工作区以地图为主体，任务面板只呈现当前任务的输入和结果。账号菜单集中管理全局操作。地图负责表达空间关系、搜索和编辑对象，改变规划条件不重置视野。地域和道路管理通过地图及对象编辑表单完成，不另设重复的管理页或结果列表。

深浅色使用同一套组件结构，以中性灰、表面明度和细边区分层次。视觉参数由[主题模块](../src/ui/Theme.cpp)和[样式表](../resources/theme.qss)维护。

管理端采用紧凑的记录列表，选中记录后显示编辑和删除操作；编辑弹窗在对应字段旁显示输入错误。

参考：[Linear 界面重构](https://linear.app/now/how-we-redesigned-the-linear-ui)、[Apple 地图设计指南](https://developer.apple.com/design/human-interface-guidelines/maps)。

## 路网模型

[动态顺序表](../src/structures/SeqList.h) 用于保存顶点、用户、日志及算法中的顺序数据。

[Graph](../src/structures/Graph.h) 采用链式邻接表：顶点保存地域资料和首边指针，无向边在两端各有一个边结点。图的空间复杂度为 O(V + E)。[基本操作](../src/structures/Graph.cpp) 直接维护邻接链表，删除顶点后同步调整邻接顶点下标。

边结点的 `order` 和 `forward` 保存录入次序与方向，[Records::roadsInOrder](../src/system/Records.cpp) 据此恢复录入顺序供地图和文件输出使用。账号、日志、地域和道路检索均由 Records 顺序遍历并调用 BF 匹配；道路检索返回已有显示道路表中的匹配下标，界面负责定位和呈现。

## 数据持久化

正式环境将当前数据保存为 JSON 文件，字段及数组顺序如下；存档位置见[数据备份与恢复](USAGE.md#数据备份与恢复)。

| 字段 | 存储内容 |
| --- | --- |
| `regions` | 数组，单项为 `[名称, 补给, x, y]`，行序决定顶点下标 |
| `roads` | 数组，单项为 `[起点下标, 终点下标, 里程, 危险值]` |
| `users` | 账号资料、角色及随机盐、密码派生哈希 |
| `logs` | 按时间倒序保存日志对象，包括时间、账号、操作 |

`Records::load()` 首次读取内嵌的[初始数据](../data/atlas.json)并创建初始账号，否则读取已有存档。加载时依次插入顶点和无向边，检查必要的文件字段格式，并复用账号、地域编辑的有效性约束，包括账号及地名的唯一性和首尾空白检查。道路端点、权值及重边由 Graph 统一检查。

[文件读写](../src/system/File.cpp) 保留最近一次成功读取或写入的 JSON 字节。`Records::save()` 把修改和日志一起写入 QSaveFile，提交成功后替换存档。写入失败时用同一个读取函数从保留的内容恢复图、用户和日志。

密码采用随机盐和 PBKDF2-SHA256 派生哈希校验，其他资料和日志为明文。两套数据相互独立，演示修改仅保存在内存中。

## 规划算法

| 算法 | 课程知识点 | 实现 |
| --- | --- | --- |
| Dijkstra | 邻接表、顺序选点、前驱回溯 | [Dijkstra.cpp](../src/algorithms/Dijkstra.cpp) |
| 回溯搜索 | 深度优先搜索、回溯、剪枝 | [MaxSupply.cpp](../src/algorithms/MaxSupply.cpp) |
| Kruskal | 最小堆、并查集、贪心 | [Kruskal.cpp](../src/algorithms/Kruskal.cpp) |
| Floyd | 动态规划、距离矩阵、路径还原 | [Floyd.cpp](../src/algorithms/Floyd.cpp) |

算法原理、数据结构示意和课程算例分析见 [课程设计报告](../report/main.tex) 的详细设计与测试章节。

## 异步计算与回放

补给搜索独占本次查询建立的邻接表。切换条件或编辑路网时，界面通知旧任务停止。递归搜索和界面接收结果时都检查同一个停止令牌，已取消的结果不会覆盖新方案。

路径查询和道路建设仅在演示模式记录计算步骤，并使用同一控件逐步显示计算结果。选址的方案对比读取候选结果，不记录 Floyd 矩阵的中间步骤。
