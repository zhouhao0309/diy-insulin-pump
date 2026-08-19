# iOS 插件（Loop）—— HealthKit CGM 数据源

本目录保存本项目的 Loop 自定义代码，用于接入 `LoopWorkspace`（LoopKit 的 Loop App）。

> ⚠️ 同主 README 免责声明：仅用于学习，禁止任何人体使用。

## 文件说明

| 文件 | 作用 | 集成位置 |
|---|---|---|
| `HealthKitCGMManager.swift` | 核心：实现 `CGMManager` 协议，从苹果健康读取血糖（欧态 App 写入），过滤/去重后喂给 Loop | 复制到 `LoopWorkspace/Loop/Loop/Managers/` |
| `HealthKitCGMManager+UI.swift` | UI：授权引导页 + 设置页 | 同上 |
| `CGMManager-registry.swift` | **修改过的注册文件**（对照 Loop 原版 `Managers/CGMManager.swift`），把 `HealthKitCGM` 加进 `staticCGMManagersByIdentifier` 与 `availableStaticCGMManagers` | 用它的注册逻辑替换原文件对应部分 |

## 集成要点（对应 `docs/healthkit-cgm-plugin.md`）

1. 把两个 `.swift` 文件放进 `Loop/Loop/Managers/`
2. 把 `CGMManager.swift` 的注册字典与列表改为本目录 `CGMManager-registry.swift` 中的写法（即加入 `HealthKitCGMManager`）
3. 在 Xcode 中把新文件加入 Loop target（工程非同步文件夹，需手动 Add Files）
4. 免费账号构建需删除 Siri/Push/NFC/Time-Sensitive 能力，并给 Loop target 加编译标志 `-DSIRI_DISABLED`（详见 `docs/loop-device-install.md` 故障排查）

## 完整集成过程

见仓库 `docs/` 目录下的：
- `docs/loop-build-mac.md`（构建 + AltStore 续签）
- `docs/loop-device-install.md`（真机安装步骤 + 免费账号踩坑）
- `docs/healthkit-cgm-plugin.md`（插件设计）
