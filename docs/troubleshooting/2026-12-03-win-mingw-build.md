# 2026-12-03 Windows 本地构建：MSVC 被 GCC 参数拦住，改走 MSYS2 mingw64

不改 `third_party/krkrsdl2`。Windows 本地验证固定用 MSYS2 mingw64，产物名是 `tvpwin64.exe`。

## MSVC 为什么失败

上游 `third_party/krkrsdl2/CMakeLists.txt` 在 WIN32 上无条件追加 GCC/MinGW 参数，不是按编译器分支：

- 约 292–324 行：`-static -static-libstdc++ -static-libgcc -municode -Wl,--subsystem,windows`，以及 `-msse2` / `-mavx2`
- 约 401–403 行：`-Wno-non-virtual-dtor`

本机用 VS 2026 Build Tools 的 `cl.exe`（MSVC 14.51.36231）加 NMake Release 配置能过，编译立刻失败：

```
cl: 命令行 error D8021 :无效的数值参数“/Wno-non-virtual-dtor”
```

生成的链接行里还有 `-static -static-libstdc++ -static-libgcc -municode -Wl,--subsystem,windows`。vcpkg 解决不了，这是编译器参数不兼容，不是缺库。SDL2 已由子模块 `external/SDL` 静态编进工程，不需要单独装。

上游 CI 的 Windows job 也不是 MSVC，而是容器 `ghcr.io/uyjulian/tvp_win32_build_container` 里的 `x86_64-w64-mingw32-gcc/clang`。64 位目标名在 `CMakeLists.txt` 约 617–618 行写成 `tvpwin64`，不是 `krkrsdl2`。

## 本机工具链

- MSYS2 `C:\msys64`，winget 包 `MSYS2.MSYS2` 20260927
- 首次 `pacman -Syu` 升级 bash/filesystem/msys2-runtime/pacman 后会按设计杀掉当前终端，再开一次才算装完
- mingw64：gcc 16.2.0、cmake 4.5.1、ninja 1.13.2、nasm 3.02、pkgconf 3.0.11
- 配置必须把 `C:\msys64\mingw64\bin` 放在 PATH 最前，并显式指定 `gcc.exe` / `g++.exe` / `windres.exe`，否则会再次捡到 MSVC
- 旧的 MSVC `build-win/` 缓存要删掉再配。Ninja Release 配置约 199 秒，编译 752 步，exit 0

产物：`build-win/tvpwin64.exe`，13,872,987 字节（13.23 MB）。

## DLL

`objdump -p build-win/tvpwin64.exe` 只导入 Windows 系统 DLL：

`ADVAPI32.dll` `GDI32.dll` `IMM32.dll` `KERNEL32.dll` `msvcrt.dll` `ole32.dll` `OLEAUT32.dll` `SETUPAPI.dll` `SHELL32.dll` `USER32.dll` `VERSION.dll` `WINMM.dll`

没有 `libgcc_s_seh-1.dll`、`libstdc++-6.dll`、`libwinpthread-1.dll`。`-static -static-libstdc++ -static-libgcc` 生效，启动脚本不用补 MinGW 运行时。`run-demo.ps1` 仍会在这几个名字出现时从 `C:\msys64\mingw64\bin` 拷到启动目录。

## 演示包

用户指定的 `https://github.com/krkrsdl2/krkrsdl2-kag` 不存在（`Repository not found`）。官方演示是 [krkrsdl2/krkrsdl2-kag3-demo](https://github.com/krkrsdl2/krkrsdl2-kag3-demo)，已浅克隆到被忽略的 `tmp_demo/krkrsdl2-kag`，子模块 `external/kag3`。

仓库根没有 `startup.tjs`。官方 `build.sh` 是把 `external/kag3/data` 和 `data-demo` 叠到一起再打包。`run-demo.ps1` 用同样的顺序叠到 `tmp_demo/krkrsdl2-kag/runtime`，不把这些文件提交进主仓。

## 启动路径

`src/core/base/sdl2/SysInitImpl.cpp` 里旧的命令行选目录代码在 `#if 0` 中（约 1084–1284 行）。现行逻辑先在可执行文件旁边找 `content-data` / `data.xp3` / `data.exe` / `data`。若一个都没有，`if (!found_dir.length())` 会把工程目录标成已选且路径为空，后面的工作目录和参数就被跳过。

脚本因此在 `tmp_demo/krkrsdl2-kag/launch/` 放 `tvpwin64.exe` 的硬链接，并建 `data` 目录联接指向 `runtime`，再把 `runtime` 当作参数和工作目录传进去。这是启动布局，不是底座补丁。

验收：

```powershell
.\run-demo.ps1
```
