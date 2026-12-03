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

`10.14` 不是可用的 iOS 最低版本。后续正式打包需把 `MinimumOSVersion` 修正为 iOS 15.0+。
