# 大周防务建设规划系统

[![Release](https://img.shields.io/github/v/release/Consciencieux/Defense-planning)](https://github.com/Consciencieux/Defense-planning/releases/latest)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C)](docs/BUILD.md)
[![Qt 6](https://img.shields.io/badge/Qt-6-41CD52)](docs/BUILD.md)
[![MIT License](https://img.shields.io/badge/License-MIT-blue)](LICENSE)

本项目是江苏大学《数据结构与算法设计》课程设计。题目以虚构的大周王朝及智慧城市研究院为背景，要求建立可维护的地域与道路网络，并完成三类图上的规划问题。程序采用 C++20、Qt 6 Widgets 和 CMake 开发。

课设要求至少建立 10 个地域、22 条道路，支持两类用户及文件保存。系统内置 12 个地域、23 条道路，以带权无向图表示路网，采用教材中的顺序表、链式邻接表、最小堆等数据结构。

## 主要功能

- **研究员**：浏览和编辑地图中的地域与道路，执行路径查询、道路建设和选址三类课程算例。
- **管理员**：管理研究员账号，查询、修改和删除使用日志。
- **演示模式**：无需密码即可进入，使用独立的演示数据；研究员可分步查看计算过程。

正式存档保存在本机，演示数据在程序退出后重置。

## 安装与运行

从 [Releases](https://github.com/Consciencieux/Defense-planning/releases) 下载对应平台的压缩包并解压。macOS（Apple Silicon）打开 `Dazhou.app`，Windows x64 运行 `Dazhou.exe`，Linux x64 运行 `bin/Dazhou`。从源码编译见[构建指南](docs/BUILD.md)。

## 初始账号

| 角色 | 账号 | 密码 |
| --- | --- | --- |
| 研究员 | `zhou` | `zhou123` |
| 管理员 | `admin` | `admin123` |

## 文档

- [使用手册、数据备份与课程演示](docs/USAGE.md)
- [系统架构、业务能力与算法设计](docs/ARCHITECTURE.md)
- [仓库结构](docs/STRUCTURE.md)
- [构建、测试与部署](docs/BUILD.md)
- [课程设计报告源码](report/main.tex)（[编译方法](docs/BUILD.md#课程设计报告)）
- [贡献指南](CONTRIBUTING.md)
- [更新记录](CHANGELOG.md)
