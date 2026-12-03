# AGENTS.md

本仓库是 iPadOS 原生 Kirikiri 运行时，外加 Windows 本地开发验证。以下红线对人和代理都生效。

## 架构红线

SwiftUI 外壳（`ios_shell`）严禁直接依赖引擎源码，只能通过 `core_bridge` 纯 C 接口通信。

## 底座红线

不要直接提交业务逻辑到 `third_party/krkrsdl2`。对底座的改动统一用 patch 记录到 `patches/krkrsdl2/`。

## 平台红线

本项目只做 iPadOS 原生运行时与 Windows 本地开发验证，不要花时间修 Android、Switch 或其他无关平台。

## 数据红线

严禁将任何游戏样本或演示包提交到 Git。

## Windows 本地构建

Windows 本地验证固定使用 MSYS2 mingw64（`C:\msys64`，对齐上游 `x86_64-w64-mingw32`）。不要用 MSVC：上游 `CMakeLists.txt` 无条件传入 GCC/MinGW 参数。64 位产物名是 `build-win/tvpwin64.exe`，不是 `krkrsdl2.exe`。

```powershell
$env:PATH = "C:\msys64\mingw64\bin;" + $env:PATH
cmake -S third_party/krkrsdl2 -B build-win -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_C_COMPILER=C:/msys64/mingw64/bin/gcc.exe `
  -DCMAKE_CXX_COMPILER=C:/msys64/mingw64/bin/g++.exe `
  -DCMAKE_RC_COMPILER=C:/msys64/mingw64/bin/windres.exe
cmake --build build-win
```

冒烟测试用根目录 `.\run-demo.ps1`。演示数据只放在已被忽略的 `tmp_demo/`，不要入库。
