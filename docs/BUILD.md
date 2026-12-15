# 从源码运行和打包
需要支持 C++20 的编译器、CMake 3.22 或更高版本和 Qt 6 的 Widgets、Network 模块。开发时使用 Qt 6.12.1。

## macOS

在项目根目录执行以下命令。使用 Homebrew 安装的 Qt 时，CMake 可自动查找框架。

```sh
brew install cmake qtbase
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
open build/Dazhou.app
```

需要复制到其他 Mac 时，可在构建目录外的副本中打包运行库。目标 Mac 需支持相应的处理器架构和系统版本。

```sh
ditto build/Dazhou.app dist/Dazhou.app
macdeployqt dist/Dazhou.app
codesign --force --deep --sign - dist/Dazhou.app
```

## Windows

在 Visual Studio 的 x64 开发者 PowerShell 中使用 MSVC 版 Qt。按实际安装目录设置 Qt 路径。

```powershell
$qt = "C:/Qt/6.12.1/msvc2022_64"
cmake -S . -B build -A x64 -DCMAKE_PREFIX_PATH="$qt"
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
& "$qt/bin/windeployqt.exe" --release build/Release/Dazhou.exe
& "./build/Release/Dazhou.exe"
```

## 本地文件

初始数据和样式随程序编译。首次运行在用户数据目录创建 dazhou.json。macOS 位于 ~/Library/Application Support/Dazhou，Windows 位于 %APPDATA%/Dazhou。备份时退出程序，复制该文件即可。
