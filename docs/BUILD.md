# 构建指南

项目使用 CMake 3.22 或更高版本、支持 C++20 的编译器和标准库，以及 Qt 6 的 Widgets、Network 模块。开发环境使用 Qt 6.12.1。以下命令均在项目根目录执行。

## macOS

安装 Xcode 命令行工具后，使用 Homebrew 安装依赖并编译程序。

```sh
brew install cmake qtbase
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
cmake -S . -B build -A x64 -DCMAKE_PREFIX_PATH="$qt"
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
& "$qt/bin/windeployqt.exe" --release build/Release/Dazhou.exe
& "./build/Release/Dazhou.exe"
```

部署时复制整个 Release 目录，保留 Qt 动态库及 platforms 子目录。

## VS Code

仓库的 `.vscode` 只保存可跨机器共用的设置。工程的 CMake 配置会导出 `build/compile_commands.json`，C/C++ 扩展从这里读取当前机器的 Qt 头文件、库路径和编译宏，不依赖手写的 Homebrew 或本机安装路径。首次打开项目，或删除过 `build` 目录后，先执行一次上面的 CMake 配置和构建，再在 VS Code 中执行 `Developer: Reload Window`。

如果问题面板仍显示找不到 Qt 头文件，检查 `build/compile_commands.json` 是否存在，并执行 `C/C++: Reset IntelliSense Database`。也可以安装 CMake Tools，在 C/C++ 扩展中使用 CMake 配置提供器；它和编译数据库都是读取 `CMakeLists.txt` 的当前配置，不需要复制本机路径。终端中的编译错误不由此配置解决，需要先检查 Qt 安装路径与 CMake 配置。

## 算法测试

CTest 运行 [planning.cpp](../tests/planning.cpp)。测试图有四个地域。从 A 到 D 的最短距离为 2，最小危险值为 1，最多补给为 14。连接全图的最小总里程为 4。候选地为 A、C、D 时，允许经 B 中转，最小距离总和为 5。清空道路后，五种规划都应返回无解。

界面中的[规划实例](DEMO.md)使用初始地图，包含 12 个地域和 23 条道路。

## 常见构建错误

| 现象 | 处理方法 |
| --- | --- |
| CMake 找不到 Qt6Config.cmake | 给配置命令追加 `-DCMAKE_PREFIX_PATH="Qt 安装目录"`，指定包含 `lib/cmake/Qt6` 的目录 |
| 编译器找不到 stop_token 或 jthread | 检查 CMake 选中的编译器和标准库是否支持这两个 C++20 特性 |
| CTest 找不到测试 | 配置时加上 `-DBUILD_TESTING=ON` 并重新构建。多配置工程还需指定与构建时一致的配置 |
| Windows 缺少 Qt 动态库或平台插件 | 使用构建时同一套 Qt 的 windeployqt 重新部署 |

## 源码打包

保留根目录的 CMakeLists.txt、README.md、CHANGELOG.md，以及 src、resources、data、tests 和 docs 目录。CMake 会把初始地图、主题样式模板和 SVG 线性图标编入应用。若系统缺少 SVG 图片插件，程序会用同一套 1.5px 矢量绘制生成高清图标缓存。构建目录、[个人存档](DATA.md)、主题图标缓存和 IDE 缓存无需打包。
