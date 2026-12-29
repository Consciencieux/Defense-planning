# 仓库结构

```text
course-design/
├── .github/
│   └── workflows/
│       └── release.yml # 自动构建与发布
├── .vscode/           # VS Code 配置
├── CMakeLists.txt
├── src/
│   ├── core/          # 数据模型
│   ├── algorithms/    # 规划算法
│   ├── storage/       # 存档
│   ├── ui/            # 窗口、管理、主题及共享界面控件
│   │   └── planning/  # 规划工作区、面板、地图工具与编辑
│   ├── map/           # 地图绘制与交互
│   └── main.cpp
├── resources/
│   ├── icons/         # SVG 图标和应用标志
│   ├── terrain/       # 浅色和深色 PNG 地图背景
│   └── theme.qss
├── data/
│   └── atlas.json     # 初始地图
├── tests/
│   └── planning.cpp
└── docs/
    ├── ARCHITECTURE.md
    ├── BUILD.md
    ├── STRUCTURE.md
    └── USAGE.md
```
