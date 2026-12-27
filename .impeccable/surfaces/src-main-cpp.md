---
version: 1
slug: "src-main-cpp"
primary_target: "src/main.cpp"
related_targets: ["src/ui/Planning.cpp","src/map/Atlas.cpp","src/ui/Manage.cpp","src/ui/Login.cpp"]
---

# 路网规划

## Direction contract

研究员在同一张路网上比较路线、查看连通方案和决定驻地。管理员按账号和时间查找记录。

以 Linear 的列表与详情联动、Apple 地图的路径对照为参考。让地图承载整幅窗口，独立的左侧操作区显示当前任务与选择。保留地域的相对位置，切换路线时共用路段保持稳定。用地形色面、水系、带边线的道路、独立地名和端点标志分层，标注随缩放和选择变化。

进入路径视图即显示起终点与可比较的方案。切换到选址时在图上直接指出入选地。回放时以当前步骤为主，退出后恢复选中的方案。后台列表把筛选和行操作放在记录附近。
