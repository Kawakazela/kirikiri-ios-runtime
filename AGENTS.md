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
