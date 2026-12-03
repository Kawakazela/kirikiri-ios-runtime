# 2026-12-03 第 0 步 iOS 构建实测

底座仓库 `Kawakazela/krkrsdl2`，提交 `aea4921`，Actions run `46933220951`。Runner 为 `macos-15`，Xcode 16.4，iPhoneOS 18.5 SDK。`build-ios-cmake` 成功，产物为 `krkrsdl2-ios-appbundle`。本次只验证 iOS，没有改 Android、Switch 或 release。

## vendored FreeType 的 Byte 未定义

`external/krkrz/external/freetype/src/gzip/zconf.h` 使用过期守卫：

```c
#if !defined(MACOS) && !defined(TARGET_OS_MAC)
typedef unsigned char Byte; /* 8 bits */
#endif
```

iPhoneOS SDK 会定义 `TARGET_OS_MAC`，于是跳过 `typedef unsigned char Byte`。真正提供 `Byte` 的是 `MacTypes.h`，它定义 `__MACTYPES__`，但这个编译单元并没有包含它。后面的 `typedef Byte FAR Bytef` 因此报 `unknown type name 'Byte'`。上游 zlib 1.2.13 的现行守卫是 `#if !defined(__MACTYPES__)`。

处理只发生在底座仓库的 `.github/workflows/ci.yml`：iOS job 在 cmake 之前原地把该行改成 `#if !defined(__MACTYPES__)`，并用 grep 确认补丁命中。没有 fork，也没有改 `external/krkrz` 子模块。补丁步骤成功后，iOS 构建变绿。

## MinimumOSVersion 写成了 10.14

产出的 `krkrsdl2.app` 是真机包，不是模拟器包：

- `CFBundleIdentifier` = `pw.uyjulian.krkrsdl2`
- `CFBundleExecutable` = `krkrsdl2`
- `MinimumOSVersion` = `10.14`
- `DTPlatformName` = `iphoneos`
- `DTSDKName` = `iphoneos18.5`
- 主程序是薄 Mach-O，`cputype` 为 ARM64，带 `LC_VERSION_MIN_IPHONEOS`（10.14.0，SDK 18.5.0），没有 `x86_64`，也没有 `IOSSIMULATOR`

`10.14` 不是可用的 iOS 最低版本。

成因在 `CMakeLists.txt:6-12`，这两段在 `project()` 之前执行。CI 只传了 `-DCMAKE_SYSTEM_NAME=iOS`，没有 `-DIOS=ON`，也没有 deployment target。此时 `IOS` 还没被平台模块置位，于是命中 `if((NOT IOS) AND (NOT DEFINED CMAKE_OSX_DEPLOYMENT_TARGET))`，把 `10.14` 写进缓存。`src/config/iOSBundleInfo.plist.in` 没有 `MinimumOSVersion`，Xcode 用这个缓存值生成。文件里的 iOS 默认也只是 `10.0`。正式打包必须在命令行传 `-DCMAKE_OSX_DEPLOYMENT_TARGET=15.0`，让两段 if 都跳过。见 `docs/ios-entry-analysis.md`。
