# 仓库结构

```text
.
├── .github/
│   └── workflows/
│       └── release.yml               # 多平台构建、测试与发布
├── .gitattributes                    # Git 文件属性
├── .gitignore                        # 本地构建与临时文件忽略规则
├── .vscode/
│   ├── c_cpp_properties.json         # C/C++ 代码分析配置
│   ├── extensions.json               # 推荐扩展
│   └── settings.json                 # 项目编辑器配置
├── AGENTS.md                         # 智能体开发约定
├── CHANGELOG.md                      # 版本更新记录
├── CONTRIBUTING.md                   # 开发、验证与贡献流程
├── CMakeLists.txt                    # 构建目标、依赖、资源及测试配置
├── LICENSE                           # 项目许可协议
├── README.md                         # 项目入口、安装与初始账号
├── src/
│   ├── main.cpp                      # 应用初始化、登录与工作区切换
│   ├── core/
│   │   ├── Array.h                   # 自实现动态数组
│   │   ├── Graph.h                   # 顶点、边及邻接表定义
│   │   ├── Graph.cpp                 # 图数据增删改与邻接表重建
│   │   └── MinHeap.h                 # 自实现二叉最小堆
│   ├── algorithms/
│   │   ├── Plan.h                    # 计算类型、结果及算法接口
│   │   └── Plan.cpp                  # 图算法实现
│   ├── storage/
│   │   ├── Store.h                   # 存档、账号、日志的数据定义与接口
│   │   └── Store.cpp                 # JSON 读写、密码校验与失败回滚
│   ├── map/
│   │   ├── Atlas.h                   # 地图视图与交互状态定义
│   │   ├── Atlas.cpp                 # 地图定位、缩放、几何与命中检测
│   │   └── AtlasRender.cpp           # 底图、路线、标记与文字绘制
│   └── ui/
│       ├── Controls.h                # 共用控件及搜索快捷键
│       ├── Editor.h                  # 编辑表单与校验反馈接口
│       ├── Editor.cpp                # 表单构建、错误提示与删除确认
│       ├── Login.h                   # 登录窗口与数据环境引用
│       ├── Login.cpp                 # 普通登录、演示入口及错误反馈
│       ├── Manage.h                  # 管理页面及记录操作接口
│       ├── Manage.cpp                # 研究员账号管理与日志筛选维护
│       ├── Theme.h                   # 主题色板与切换接口
│       ├── Theme.cpp                 # 色板、样式表与全局样式应用
│       ├── Window.h                  # 角色工作区接口
│       ├── Window.cpp                # 工作区构建及全局账号菜单
│       ├── Workspace.h               # 主题图标与共有界面元素
│       └── planning/
│           ├── Planning.h            # 任务状态、结果缓存及协调接口
│           ├── Planning.cpp          # 任务调度、计算、结果与回放
│           ├── PlanningMap.h         # 地图工具与搜索接口
│           ├── PlanningMap.cpp       # 搜索、图层、缩放及浮动工具栏
│           ├── PlanningPanel.h       # 任务输入及结果面板接口
│           ├── PlanningPanel.cpp     # 任务控件、指标及回放面板
│           └── Editing.cpp           # 地域道路编辑与移动撤销重做
├── resources/
│   ├── icons/                        # SVG 图标和应用标志
│   ├── terrain/                      # 浅色和深色 PNG 地图背景
│   └── theme.qss                     # 界面样式表
├── data/
│   └── atlas.json                    # 初始图数据
├── report/
│   ├── .gitignore                    # 公开报告文件跟踪清单
│   ├── main.tex                     # 报告正文、格式和图表编排
│   ├── classes.tex                  # 编码设计
│   ├── references.bib               # 参考文献
│   ├── personal.example.tex         # 公开封面占位模板
│   └── figures/                     # TikZ 源图、截图及封面图件
├── tests/
│   └── planning.cpp                  # 数据结构与图算法回归测试
└── docs/
    ├── ARCHITECTURE.md               # 模块关系、业务能力与算法设计
    ├── BUILD.md                      # 构建、测试与发布方法
    ├── STRUCTURE.md                  # 源码文件定位
    └── USAGE.md                      # 用户操作与课程演示
```

各模块的职责、调用关系及角色权限见[系统设计](ARCHITECTURE.md)。
