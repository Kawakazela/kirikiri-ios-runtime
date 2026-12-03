# iOS 入口与启动目录

只读核对 `third_party/krkrsdl2`（submodule `aea4921`）及其 SDL 2.0.22。没有改底座源码。

## 1. `data.xp3`、`startup.tjs`、`patch.xp3` 从哪读

iOS 上 `SDL_GetBasePath()` 走 `external/SDL/src/filesystem/cocoa/SDL_sysfilesystem.m`。默认 `SDL_FILESYSTEM_BASE_DIR_TYPE` 是 `resource`，返回 `[NSBundle mainBundle].resourcePath` 再加 `/`。iPhoneOS 的 resource path 就是 `.app` 根目录。第 0 步产物里 `data.xp3` 也在 `krkrsdl2.app/` 根上，和主程序同层。

工程目录选择在 `src/core/base/sdl2/SysInitImpl.cpp:1285-1359`。没有 `-nosel` 时，按这个顺序在 base path 旁找，找到就停：

1. `content-data`（目录，或文件则当成归档 `>`）
2. `data.xp3`
3. `data.exe`
4. `data`

找到文件时工程目录是 `.../krkrsdl2.app/data.xp3>`。`startup.tjs` 不是引擎单独找的同层文件。`external/krkrz/base/ScriptMgnIntf.cpp:72` 默认脚本名是 `startup.tjs`，`TVPExecuteStartupScript()`（583-591 行）用 `TVPExecuteStorage` 从当前工程目录读。所以默认是从 bundle 根的 `data.xp3` 里面读，不是从 `.app` 根的松散文件读。`-startup` 只能改脚本名（153-156 行），不能改搜索根。

`patch.xp3` 在引擎 C++ 里没有出现。同层补丁是 KAG3 脚本做的：`tmp_demo/krkrsdl2-kag/external/kag3/data/system/Initialize.tjs:48-90` 的 `useArchiveIfExists("patch.xp3")`，条件是 `Storages.isExistentStorage(System.exePath + name)`。`System.exePath` 来自 `TVPGetAppPath()`（`StorageImpl.cpp:679-682`），即 `ExePath()` 的目录。

iOS 的 `ExePath()`（`Application.cpp:130-186`）不走 Win32 / macOS `proc_pidpath`。`TARGET_OS_IPHONE` 为真，最后落到 `_wargv[0]`。SDL 启动时 argv0 是 bundle 里的主程序，所以 `exePath` 也是 `.app` 根。KAG3 因此会找同层的 `patch.xp3`、`patch2.xp3`……以及 `patch.tjs` 并不在这段逻辑里；`patch.tjs` / `xp3filter.tjs` 只在脚本自己 `Scripts.execStorage` 时才会出现。引擎不会自动挂它们。

## 2. 工程目录、存档、插件怎么传才稳

不要依赖 iOS 启动参数。`UIApplicationMain` 拿到的 argv 只有进程自己的 argv0。Phase 1 在 Windows 上看到的选择缺陷在 iOS 同样存在：`SysInitImpl.cpp:1353` 写成了 `if (!found_dir.length())`。四个候选都没有时，它把空路径标成已选工程目录，后面的 cwd / argv 选择（1362 行起）被跳过。bundle 里没有 `data.xp3` 或 `data/` 时，工程目录是空的。

稳妥做法：

- 工程目录：打包时把 `data.xp3` 或 `data/` 放进 `.app` 根。流水线用空的 `data.xp3` 只为满足 CMake 的 `EMBED_DATA_PATH`（`CMakeLists.txt:139`、674-679 行），不下载游戏样本。
- 存档：`-datapath` 在 `SysInitImpl.cpp:1923-1925`。非 Windows 且没传时，`ApplicationSpecialPath.h:82-98` 使用 `SDL_GetPrefPath(NULL, "krkrsdl2")`，即 `Library/Application Support/krkrsdl2/`。这是可写的，比 `$(exepath)/savedata` 稳。外壳要改存档位置时，在进入引擎前写同层 `.cf`，或由 `core_bridge` 在调用 `SDL_main` 前塞进参数；不要等 SwiftUI 按钮再改 argv。
- 插件：自动扫描 `.tpm` 在 `PluginImpl.cpp:584` 的 `#if 0` 里，iOS 不会自动加载。显式路径默认是 `${ORIGIN}:${ORIGIN}/system:${ORIGIN}/plugin`（`StorageImpl.cpp:1430`），可用环境变量 `KRKRSDL2_PATH` 或 `-krkrsdl2_pluginsearchpath` 覆盖。iOS 不能加载任意 `.dll` / `.tpm`。原生插件应静态链进 `plugins_native`，经 `core_bridge` 注册，不要走插件搜索路径。

## 3. SDL 是否接管 `UIApplicationMain`，外壳从哪切

会接管。

- `external/SDL/src/main/uikit/SDL_uikit_main.c:14-17` 的 `main` 调用 `SDL_UIKitRunApp(argc, argv, SDL_main)`。
- `SDL_uikitappdelegate.m:61` 调用 `UIApplicationMain`，delegate 是 `SDLUIKitDelegate`。
- `didFinishLaunching` 之后 `postFinishLaunch`（349 行）在主线程调用 `forward_main`，也就是 `SDL_main`。
- `src/core/sdl2/SDLEntrypoint.cpp:11-34` 的 `SDL_main` 调 `krkrsdl2_init_platform()`，再调 `krkrsdl2_run_main_loop()`。
- 主循环是 `SDLApplication.cpp:3050` 的 `while (process_events())`，堵在 UIKit 主线程上。`postFinishLaunch` 里的 `exit()` 被注释掉（360 行），`UIApplicationMain` 也不会返回。

因此 SwiftUI `App` / `UIApplicationDelegate` 不能和现有入口并存。`core_bridge` 的切入点是：外壳自己持有 `UIApplicationMain`，编译引擎时定义 `SDL_MAIN_HANDLED`，在桥的 C 入口里 `SDL_SetMainReady()` 后再调用现在的 `SDL_main` 等价初始化。桥只暴露纯 C：设置工程目录与 `-datapath`、启动、泵事件、停止。`ios_shell` 不包含引擎头文件。SDL 的 `UIWindow` 也不能直接交给 SwiftUI；后续要在桥后面拿 SDL 的 root view controller，再嵌进外壳。

## 4. 该放进 `patches/krkrsdl2/` 的上游缺陷

已经沉淀、并由 `scripts/apply_patches.sh` 应用的：

- `0001-freetype-zconf-mactypes.patch`。`zconf.h:218` 用 `TARGET_OS_MAC` 跳过 `typedef unsigned char Byte`，iPhoneOS 会定义这个宏，而本编译单元没有 `__MACTYPES__`。改成 `#if !defined(__MACTYPES__)`，与上游 zlib 1.2.13 一致。

流水线用命令行避开、暂不改底座的：

- `CMakeLists.txt:6-12` 在 `project()` 之前执行。只传 `-DCMAKE_SYSTEM_NAME=iOS` 时 `IOS` 还是空，于是走进 `set(CMAKE_OSX_DEPLOYMENT_TARGET 10.14)`。plist 模板没有 `MinimumOSVersion`，Xcode 把这个值写进包。正式打包必须在命令行传 `-DCMAKE_OSX_DEPLOYMENT_TARGET=15.0`。即便误传 `-DIOS=ON` 而不传 deployment target，也会落到文件里的 `10.0`，仍然不够。

已经沉淀的目录选择补丁：

- `patches/krkrsdl2/0002-fix-sysinit-dir-selection.patch` 把 `SysInitImpl.cpp:1353` 的 `if (!found_dir.length())` 改成 `if (found_dir.length())`。空路径不再标成已选，后面的 argv 工程目录可以生效。

接入真实引擎之前仍要补的 patch：

- 链接时去掉 `SDL_uikit_main.c` 对 `UIApplicationMain` 的占用，或提供可替换的 delegate 类名。否则 `core_bridge` 无法把生命周期交回 SwiftUI。
- `ExePath()` 仍返回 argv0。0002 只放开工程目录选择，不改变 `System.exePath`。见下面的设计笔记。

不需要 patch 的：

- `.tpm` 自动加载保持关闭。iOS 插件走静态注册。
- `patch.xp3` 不在引擎里自动挂载。要同层补丁，就把它放进游戏目录，并让 KAG3 `Initialize.tjs` 去挂；这是脚本契约，不是底座 C++ 缺陷。

## 5. 接入真实引擎时的路径与帧循环

这是设计笔记，不是本轮补丁。本轮引擎侧只沉淀 0002。

`System.exePath` 要指到游戏目录，而不是 `.app` 根。KAG3 `Initialize.tjs` 用 `System.exePath + "patch.xp3"` 找同层补丁。`System.exePath` 来自 `ExePath()` 的目录。iOS 的 `ExePath()` 落到 argv0，目录是只读 `.app` 根。0002 只让非空的 `found_dir` 写入 `TVPProjectDir`，空路径不再挡住后面的 argv。它不改 `ExePath()`。所以只把工程目录交给 argv 时，脚本仍会去 `.app` 根找 `patch.xp3`。

接入真实引擎时，`krkr_init_with_profile` 已经解析出 `entry_dir`。再补一张只改 `ExePath()` 的补丁，让它返回 `<entry_dir>/krkrsdl2` 这种伪可执行路径。`ExtractFileDir` 就是 `Documents/Games/<game_id>/`。不要返回 `.app` 根，也不要把 `save_dir` 塞进 `ExePath()`。存档对应 `-datapath`（`SysInitImpl.cpp:1923-1925`）。真实后端在调用现有初始化前写入这个参数。外壳启动前把 bookmark 解析出的绝对路径写进启动副本的 `save_dir`；当前 stub 只记录这个字符串。

帧循环不能继续用 `krkrsdl2_run_main_loop()`。那个函数是 `while (process_events())`，会占住 UIKit 主线程。`CADisplayLink` 不能调用它。真实后端把 `krkr_step_frame` 实现成调用一次 `process_events()` 然后返回。外壳自己持有 `UIApplicationMain`，编译引擎时定义 `SDL_MAIN_HANDLED`，由宿主视图的 `CADisplayLink` 传入 `duration`。当前 stub 只记录 `delta_sec` 并立即返回，用来把这个契约固定下来。
