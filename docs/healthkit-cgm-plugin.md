# 方案 A：HealthKit CGM 数据源插件设计

> 目标：在 Loop fork 中加入一个 CGMManager 插件，**直接读取苹果健康里的血糖**（欧态健康 App 已秒级写入），把数据喂给 Loop 闭环。完全绕开 Nightscout / 快捷指令 / 安卓桥。
> 依据：LoopKit `CGMManager` 协议（[源码](https://github.com/LoopKit/LoopKit/blob/dev/LoopKit/DeviceManager/CGMManager.swift)），参考实现 `MockCGMManager`（LoopKit 仓库 MockKit）。
> 前置：`docs/loop-build-mac.md` 的原版 Loop 已能在 iPhone 上跑。

## ✅ 实现状态（2025-08-16）

**代码已写好并挂入工程**（克隆的 `LoopWorkspace` 内）：

| 文件 | 位置 | 内容 |
|---|---|---|
| `HealthKitCGMManager.swift` | `Loop/Loop/Managers/` | 核心：CGMManager + GlucoseDisplayable 实现，`fetchNewDataIfNeeded` 从健康库读最新血糖（过滤 20–800 mg/dL、排除手动录入、按日期去重防反馈循环）、状态判定（10 分钟超时）、rawState 持久化 |
| `HealthKitCGMManager+UI.swift` | `Loop/Loop/Managers/` | UI：授权引导页（SwiftUI）+ 设置页（来源/最后数据/状态） |
| `Loop/Loop/Managers/CGMManager.swift`（已改） | — | 注册 `HealthKitCGM` 到 `staticCGMManagersByIdentifier` 与 `availableStaticCGMManagers` |
| `Loop.xcodeproj/project.pbxproj`（已改） | — | 4 处引用（buildFile ×2、fileRef ×2、group children ×2、sources phase ×2），`plutil` 校验通过 |

**待办**：
- [x] 全量编译验证通过（**2025-08-16 ✅**：LoopWorkspace 含插件零错误 `BUILD SUCCEEDED`；修复过程记录：HKDevice 参数名适配、DeviceManagerUI 图片属性、CompletionDelegate 方法名、LabeledContent→HStack、self 显式捕获）
- [ ] 真机构建 + 签名（按 `docs/loop-device-install.md`）
- [ ] 测试计划 5 阶段（见下文）

---

## 1. 架构定位

```
欧态 M8 → 欧态健康 App → 苹果健康（秒级同步✅）
                              ↑
                    ┌─────────┴──────────┐
                    │  HealthKitCGMPlugin │（本项目，Loop fork 内的 CGMManager）
                    │  fetchNewDataIfNeeded 轮询健康库，取最新血糖
                    └─────────┬──────────┘
                              ↓
                        Loop 闭环算法 → 自研泵（后续）
```

- 插件是 **Loop App 内的一个模块**（不是独立 App），实现 LoopKit 的 `CGMManager` 协议
- Loop 会周期性调用 `fetchNewDataIfNeeded` 来取数据——**轮询由 Loop 驱动，插件无需自己开定时器**
- `providesBLEHeartbeat = false` 时，Loop 用内部定时器轮询（默认 5 分钟，与 CGM 节奏一致）

## 2. 需要实现的协议（对照真实源码）

### 2.1 核心方法

```swift
public protocol CGMManager: DeviceManager {
    // 每次被调用时：查健康库最新样本，返回结果
    func fetchNewDataIfNeeded(_ completion: @escaping (CGMReadingResult) -> Void)

    var cgmManagerStatus: CGMManagerStatus { get }      // 传感器会话是否有效
    var providesBLEHeartbeat: Bool { get }              // 返回 false（我们靠轮询）
    var glucoseDisplay: GlucoseDisplayable? { get }     // mmol/L 显示（中国用户）
    var managedDataInterval: TimeInterval? { get }      // nil（不自动删除）
    static var healthKitStorageDelay: TimeInterval { get } // 0
    var shouldSyncToRemoteService: Bool { get }         // true 可同步 Nightscout 等
    var delegateQueue: DispatchQueue! { get set }
    // ...（状态观察者、删除等可选默认实现）
}
```

### 2.2 返回类型

```swift
public enum CGMReadingResult {
    case noData            // 无新数据且现有数据可靠
    case unreliableData    // 有新数据但不可靠（如欧态 App 暂停写入超时）
    case newData([NewGlucoseSample])  // 新数据
    case error(Error)
}
```

`NewGlucoseSample` 关键字段：`quantity`（HKQuantity，mg/dL）、`date`、`isDisplayOnly`、`wasUserEntered`。

## 3. 关键实现设计

### 3.1 数据读取（fetchNewDataIfNeeded 内部）

```swift
// 1. 请求 HealthKit 读取授权（bloodGlucose 类型）——首次需用户同意
// 2. 锚定查询，取"上次同步时间之后"的样本：
let predicate = HKQuery.predicateForSamples(withStart: lastSyncDate, end: nil)
// 3. 过滤与转换：
//    - 数值范围 20–800 mg/dL 之外 → 丢弃
//    - 单位：HealthKit 一律 mg/dL 存储，直接取
//    - 去重：跳过 date 与已同步样本精确匹配的条目
//      （Loop 也会把我们上报的样本写回健康库，按 date 去重避免循环上报）
// 4. 更新 lastSyncDate = 最新样本日期
// 5. 返回 .newData(samples) 或 .noData
```

### 3.2 状态判定

| 条件 | cgmManagerStatus |
|---|---|
| 最近样本 ≤ 10 分钟前 | `hasValidSensorSession = true`，`lastCommunicationDate = 样本时间` |
| 最近样本 > 10 分钟前 | `hasValidSensorSession = false`（欧态/健康链路中断） |

### 3.3 单位与显示（中国用户 mmol/L）

`glucoseDisplay` 实现 `GlucoseDisplayable`：`glucoseUnit = .millimolesPerLiter`，低/高/危急阈值按 mmol/L 设置（如 3.9 / 10.0 / 13.9）。

### 3.4 集成步骤（在 loop-build-mac.md 的工程上）

1. 在 `LoopWorkspace/Loop` target 下新增目录 `Loop/HealthKitCGM/`
2. 放入两个文件：`HealthKitCGMManager.swift`（协议实现）+ `HealthKitCGMManager+UI.swift`（设置界面，`CGMManagerUI` 协议，含"授权 HealthKit"按钮和连接状态）
3. 在 CGM 设置注册处把插件加进可选数据源列表（参照 MockKit 的注册方式）
4. 构建安装 → Loop 设置 → 添加 CGM → 选 "HealthKit" → 授权 → 曲线出现

## 4. 已知限制与对策

| 限制 | 说明 | 对策 |
|---|---|---|
| 深度后台可能延迟 | 非 BLE 数据源依赖 iOS 调度，锁屏长时间可能延迟几分钟 | 属可接受范围（CGM 5 分钟粒度）；如不够，后续可加 BGTaskScheduler 保活 |
| Loop 写回健康库 | Loop 默认把上报样本写回 HealthKit | 按 date 去重；`healthKitStorageDelay` 可设 >0 观察 |
| 无趋势箭头 | 健康库样本无 direction 字段 | Loop 会用斜率估算趋势，闭环计算不受影响 |
| 欧态写入中断不可见 | 健康库不报"传感器故障" | 靠 `hasValidSensorSession` 超时判定 + Loop 的"数据陈旧"报警 |

## 5. 测试计划

| 阶段 | 内容 | 通过标准 |
|---|---|---|
| 1 | 模拟器/真机：插件出现、授权弹窗正常 | 能授权 |
| 2 | 佩戴欧态，Loop 曲线出现 | 曲线与欧态 App 一致（±1 点） |
| 3 | 移除欧态 App 写入 15 分钟 | Loop 显示"数据陈旧"报警 |
| 4 | 恢复写入 | 数据自动续上，无重复点 |
| 5 | 与指尖血糖对照 3 天 | 数值偏差符合 CGM 误差预期（±20%） |

## 6. 交付物清单

- [ ] `HealthKitCGMManager.swift`（核心 ~200 行）
- [ ] `HealthKitCGMManager+UI.swift`（设置界面 ~150 行）
- [ ] Loop 工程注册与构建通过
- [ ] 5 阶段测试记录

## 7. 之后

插件稳定后，方案 B（快捷指令桥/Nightscout）退役；闭环数据链路定稿为：

`欧态 M8 → 欧态健康 App → 苹果健康 → HealthKitCGMPlugin → Loop → 自研泵`
