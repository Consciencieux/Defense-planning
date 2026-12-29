# 构建指南

项目使用 CMake 3.22 或更高版本、支持 C++20 的编译器和标准库，以及 Qt 6 的 Widgets、Network 和 Svg 模块。开发环境使用 Qt 6.12.1。以下命令均在项目根目录执行。

## macOS

安装完整的 Xcode 26 或更高版本，确保 `xcrun --find actool` 能找到资源编译器。CMake 使用它将 `resources/Dazhou.icon` 编译为应用包内的图标资源。使用 Homebrew 安装 Qt 和 CMake 后即可构建。

```sh
brew install cmake qtbase qtsvg
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
open build/Dazhou.app
```

如需在其他 Mac 上运行，可将 Qt 运行库打包到应用副本中。目标 Mac 的处理器架构和系统版本须与该应用兼容。

```sh
ditto build/Dazhou.app build/release/Dazhou.app
macdeployqt build/release/Dazhou.app
codesign --force --deep --sign - build/release/Dazhou.app
```

## Windows

安装 MSVC 版 Qt，在 Visual Studio 的 x64 开发者 PowerShell 中将 `$qt` 设为实际安装目录。

```powershell
$qt = "C:/Qt/6.12.1/msvc2022_64"
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_PREFIX_PATH="$qt"
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
& "$qt/bin/windeployqt.exe" --release build/Release/Dazhou.exe
& "./build/Release/Dazhou.exe"
```

部署时复制整个 Release 目录，保留 Qt6Svg.dll、其他 Qt 动态库及 platforms、imageformats 和 iconengines 插件目录。

## Linux

使用 Qt 6.12.1 的 Linux x64 SDK（glibc 2.39 或更新版本，例如 Ubuntu 24.04），安装 CMake、C++20 编译器及 Qt 所需的系统图形依赖。构建和打包：

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
cmake --install build --prefix "$PWD/build/release"
./build/release/bin/Dazhou
```

打包需要 `patchelf`。运行需要系统的 X11/XWayland、OpenGL 和 XCB 相关库（Ubuntu 可安装 `libxcb-cursor0`、`libxkbcommon-x11-0`）。

## VS Code

安装仓库推荐的 CMake Tools 与 C/C++ 扩展，执行 CMake: Configure。C/C++ 扩展通过 CMake Tools 获取当前编译配置；Makefile 和 Ninja 生成器还会导出 `build/compile_commands.json`，Visual Studio 生成器则不生成该文件。

若提示找不到 Qt 头文件，先确认 CMake 配置成功，再执行 C/C++: Reset IntelliSense Database 或 Developer: Reload Window。

## 课程设计报告

在 macOS 安装 TeX Live（或 MacTeX），并确保系统有宋体 SC、黑体 SC、楷体 SC、华文仿宋和 Times New Roman。报告由 XeLaTeX 编译，输出放在构建目录：

```sh
cd report
latexmk -xelatex -outdir=../build/report main.tex
```

报告源码、公开封面模板和已检查的图件纳入版本控制。需要个人版时，将 `personal.example.tex` 复制为 `personal.local.tex` 后填写真实信息；没有本地文件时自动使用占位模板。个人配置与 PDF 均不提交。新增公开的报告源文件或图件时，核对内容后加入 [报告跟踪清单](../report/.gitignore)。

公开版入口 `report/release.tex` 固定读取占位模板，使用 Fandol 和 TeX Gyre Termes 字体。在 `report` 目录运行以下命令可预览发布附件：

```sh
latexmk -xelatex -interaction=nonstopmode -halt-on-error -outdir=../build/public-report release.tex
```

## 常见构建错误

| 现象 | 处理方法 |
| --- | --- |
| CMake 找不到 Qt6Config.cmake | 给配置命令追加 `-DCMAKE_PREFIX_PATH="Qt 安装目录"`，指定包含 `lib/cmake/Qt6` 的目录 |
| CMake 找不到 Qt6SvgConfig.cmake | 安装与 Qt Base 版本一致的 Qt SVG 开发模块，Ubuntu 可安装 `qt6-svg-dev` |
| 编译器找不到 stop_token 或 jthread | 检查 CMake 选中的编译器和标准库是否支持这两个 C++20 特性 |
| CTest 找不到测试 | 配置时加上 `-DBUILD_TESTING=ON` 并重新构建。多配置工程还需指定与构建时一致的配置 |
| Windows 缺少 Qt 动态库或平台插件 | 使用构建时同一套 Qt 的 windeployqt 重新部署 |

## 分发

GitHub Actions 的 [Release 工作流](../.github/workflows/release.yml) 并行构建公开版课程设计报告和 macOS ARM64、Windows x64、Linux x64 三个平台的软件包。手动运行只生成构建产物，可从 `release-report` 下载 `Dazhou-snapshot-report.pdf`。

发布前更新 [VERSION](../VERSION) 为正式版本号 `X.Y.Z`，并将[更新记录](../CHANGELOG.md)中本次 `Unreleased` 内容归档到最新的 `## X.Y.Z` 章节，顶部保留空的 `Unreleased`。提交并推送后，在 `main` 的发布提交上创建并推送对应标签：

```sh
git tag -a vX.Y.Z -m "vX.Y.Z"
git push origin vX.Y.Z
```

工作流在构建前检查 VERSION 格式、更新记录首节与最新版本、版本章节是否重复及发布说明是否非空。正式发布还要求标签与 VERSION 一致、标记的提交位于 main 历史上，并且 Unreleased 已清空。手动构建允许 Unreleased 有待发布内容。

报告编译成功且全部平台构建、测试与部署检查通过后，工作流发布三个软件包、独立附件 `Dazhou-vX.Y.Z-report.pdf` 和覆盖这四个文件的 `SHA256SUMS.txt`。包内附项目和 Qt 运行库的许可证。macOS 包使用 ad hoc 签名，未经 Apple 公证。Windows 包未进行代码签名。
