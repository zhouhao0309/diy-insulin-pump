# Loop 构建指南（Mac + 免费 Apple ID + AltStore 续签，¥0 方案）

> 目标：用**免费 Apple ID** 在自己的 iPhone（iOS 17.1+）上构建并长期使用 Loop，不花一分钱。
> 依据：Loop 官方 [LoopDocs](https://loopkit.github.io/loopdocs/)（Build with Mac + AltStore 续签）。
> 前置条件：一台 Mac（已有 ✅）、iPhone（iOS 17.1+，无 TrollStore）、一个免费 Apple ID。

---

## 为什么这套方案成立

| 项目 | 花费 | 说明 |
|---|---|---|
| Xcode | 免费 | Mac App Store 下载，仅支持 macOS |
| Apple ID（免费） | 免费 | 可构建安装 App，但 **7 天过期** |
| AltStore + AltServer | 免费 | 到期自动续签（需要一台局域网内常开的电脑跑 AltServer，Mac/Windows 均可） |
| Apple 开发者账号 $99/年 | **不买** | 只在需要"免续签 + 推送通知（远程控糖）"时才值得 |

> 代价：App 每 7 天需要续签一次（AltStore 自动完成，基本无感）；无推送通知 → Loop 的远程命令（发短信/远程大剂量）不可用，**闭环核心（自动基础率、低血糖暂停）不受影响**。

---

## 第 1 步：Mac 准备

1. Mac App Store 搜索 **Xcode** 安装（约 12GB，首次启动会装额外组件，耐心等）
2. 终端执行一次 `xcode-select --install`（若提示已安装则跳过）
3. 打开 Xcode → Settings → Accounts → 登录你的**免费 Apple ID**（会出现 Personal Team）

## 第 2 步：获取源码

```bash
# 放到一个固定目录，之后方案 A 的自定义插件也在这个工程里改
git clone --recurse-submodules https://github.com/LoopKit/LoopWorkspace.git
cd LoopWorkspace
open Loop.xcworkspace
```

## 第 3 步：配置签名（免费账号）

1. 左侧选中 **Loop** target → **Signing & Capabilities**
2. **Team** 选你的 Personal Team（免费账号）
3. **Bundle Identifier** 改成唯一的，例如 `com.你的名字.LoopZH`（免费账号要求唯一，默认值可能已被占用）
4. 确认自动签名后**没有任何红叉**；若有 entitlement 报错，先在 Signing 里把缺失的 capability 加回来（HealthKit、Background Modes 等）
5. 顶部 Scheme 选 **Loop**，目标设备选 **Any iOS Device**

## 第 4 步：构建到手机

1. iPhone 用数据线连 Mac，手机上点"信任此电脑"
2. Xcode 设备列表里选你的 iPhone → **Run**（⌘R）
3. 首次构建 5–15 分钟（后面增量构建很快）
4. 手机上：**设置 → 通用 → VPN与设备管理 → 信任开发者证书**（你 Apple ID 名下那个）
5. 桌面出现 **Loop** 图标即成功

## 第 5 步：AltStore 自动续签（解决 7 天过期）

1. Mac 上从 [altstore.io](https://altstore.io/) 下载安装 **AltServer**，开启并保持运行
2. iPhone 装 **AltStore**：AltServer 菜单栏图标 → Install AltStore → 选你的 iPhone
3. 手机上打开 AltStore → 登录同一个 Apple ID（免费）
4. AltStore → **My Apps** → 右上 + → 选择 Xcode 构建出的 Loop 的 .ipa（或用 AltStore 直接管理已装的 Loop）
5. AltStore 在 App 到期前自动续签，条件是 **AltServer 所在电脑和 iPhone 在同一 WiFi 网络且电脑开机**

> 没有 Mac 也行的替代：AltServer 有 Windows 版——家里 Windows 常开的话，同样能续签。

## 第 6 步：验证

- [ ] Loop 图标存在，能打开
- [ ] 完成首次引导（onboarding），能进入设置页
- [ ] AltStore 显示 Loop 续签倒计时（7 天），并出现"将在到期前自动刷新"提示

> 先**不要**添加泵（你的自研泵还没出生）和 CGM。这一阶段只验证工具链。方案 A 的 HealthKit 插件将在这个 fork 上开发（参照 LoopDocs 的 [Custom Edits with Mac](https://loopkit.github.io/loopdocs/build/customize-mac/) 流程）。

---

## 常见坑速查

| 现象 | 处理 |
|---|---|
| 构建报 "Signing certificate is invalid" | 免费账号证书有效期短，Xcode → Settings → Accounts → 删掉 Personal Team 重新添加 |
| 装好后打开闪退 | 手机时间与签名时间偏差；重装一次 |
| HealthKit 无数据 | 设置 → 健康 → 数据来源 → 允许 Loop 读取/写入 |
| AltStore 续签失败 | 确认 AltServer 在线、同一 WiFi；重启 AltServer |
| Xcode 升级后构建报错 | 重新 clone 或 `pod install`（LoopWorkspace 自带步骤） |

---

## 之后（方案 A 路线图）

1. ✅ 本指南：原版 Loop 上机
2. 在 fork 中加入 **HealthKit CGM 数据源插件**（读取苹果健康里欧态写入的血糖，按 Loop CGMManager 协议接入）——需要时我可以先出插件设计文档
3. 泵的 PumpManager 驱动（自研泵 BLE 对接）
