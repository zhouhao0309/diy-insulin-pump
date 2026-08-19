# Loop 真机安装 + HealthKit CGM 启用步骤

> 前置：模拟器构建通过（插件代码编译无误）→ 执行本清单。
> 参考：`docs/loop-build-mac.md`（构建与续签的详细背景）。

## 0. 前置检查

- [ ] iPhone 用数据线连 Mac，手机上点「信任此电脑」
- [ ] VPN 保持开启（首次签名与依赖解析可能要访问网络）
- [ ] Xcode 已登录你的免费 Apple ID（Xcode → Settings → Accounts）

---

## 步骤 1：Xcode 打开工程

1. Finder 打开 `/Users/zzhou/my projecy/LoopWorkspace`
2. 双击 **LoopWorkspace.xcworkspace**（不是 Loop.xcodeproj）
3. 等顶部进度条走完（索引完成）

## 步骤 2：配置签名（免费账号）

1. 左侧文件树选中工程（最顶部蓝色图标）→ 右侧选中 **Loop** target
2. 点 **Signing & Capabilities** 标签
3. **Team** 选你的 Personal Team（免费 Apple ID）
4. **Bundle Identifier** 改成唯一值，例如：`com.你的名字.LoopHealthKit`（免费账号要求全局唯一，默认值可能被占用，换一个）
5. 确认界面**没有任何红叉**；有报错就把缺失的 capability 勾回来（HealthKit、Background Modes 等）

## 步骤 3：选择真机

顶部工具栏，Scheme 旁边的设备选择器：从「Any iOS Device」或模拟器 → 改成**你的 iPhone**（已连接会直接出现）

## 步骤 4：构建并安装

1. 点 **Run**（或 Cmd+R）
2. 首次真机构建 5–15 分钟（编译 + 签名）
3. 构建成功后 iPhone 桌面出现 **Loop** 图标

## 步骤 5：信任开发者证书（必做，否则闪退）

iPhone 上：**设置 → 通用 → VPN与设备管理 → 你的 Apple ID 开发者证书 → 信任**

## 步骤 6：AltStore 自动续签（解决 7 天过期）

1. Mac 上从 [altstore.io](https://altstore.io/) 下载 **AltServer**，安装并打开（菜单栏出现图标）
2. AltServer 菜单栏图标 → **Install AltStore** → 选你的 iPhone
3. iPhone 上打开 **AltStore** → 登录**同一个** Apple ID
4. 之后 AltStore 会在 Loop 到期前**自动续签**（条件：AltServer 所在电脑开机 + 与 iPhone 同一 WiFi）

> 若 AltStore 报错装不上：AltServer 需要与 iPhone 同一网络，且 macOS 防火墙放行 AltServer。

## 步骤 7：添加 HealthKit CGM 数据源

1. iPhone 打开 **Loop**，完成首次引导（onboarding）
2. 进入 **Settings**（右下角齿轮）
3. 找到 **CGM** 区域 → **Add CGM**（添加 CGM）
4. 列表中选择 **HealthKit CGM**（本项目的插件）
5. 点「授权健康数据」→ 系统弹出健康权限 → **允许读取血糖**
6. 回到主界面等待 1–5 分钟 → 血糖曲线出现（首次会回填最近 24 小时）

## 验证清单

- [ ] Loop 主界面出现血糖曲线（与欧态 App 数值一致，±1 点）
- [ ] iPhone「健康」App → 浏览 → 血糖 → 能看到欧态持续写入的数据
- [ ] AltStore 里 Loop 显示续签倒计时（7 天）

## 故障排查

| 现象 | 处理 |
|---|---|
| 签名报错 "Personal development teams ... do not support the Time Sensitive Notifications, Siri, NFC Tag Reading, and Push Notifications" | **免费账号不支持这 4 个能力**：在 Loop target（及 WatchApp/扩展等所有 target）的 Signing & Capabilities 里逐个删除：Push Notifications、Time Sensitive Notifications、Siri、NFC Tag Reading。删后红叉消失即可 Run。代价：远程控糖/Siri 大剂量不可用，核心闭环不受影响 |
| Loop 打开闪退 | 步骤 5 的证书没信任，或重装一次 |
| 曲线一直不出现 | ① 健康 App 里确认欧态在写入 ② Loop 设置里 CGM 状态是否为「正常」③ 等 5 分钟轮询周期 |
| 授权按钮点了没反应 | 到 iPhone 设置 → 健康 → 数据来源与访问 → Loop → 手动打开血糖读取权限 |
| AltStore 续签失败 | AltServer 电脑开机 + 同一 WiFi；重启 AltServer |
| Xcode 构建报签名错误 | 免费账号证书过期：Xcode → Settings → Accounts → 删掉 Personal Team 重新添加 |

---

*完成本清单后，方案 A 数据链路即打通：欧态 M8 → 欧态健康 App → 苹果健康 → HealthKitCGM → Loop。*
