# 方案 B：苹果健康 → Nightscout → Shuggah → Loop（快捷指令桥）

> 目标链路：
> `欧态 M8 → 欧态健康 App → 苹果健康（秒级同步✅）→ iPhone 快捷指令（每 5 分钟轮询）→ Nightscout → Shuggah（跟随模式）→ Loop`
>
> 定位：**过渡方案**，零代码、今天能搭。用来自验证闭环链路；长期仍以方案 A（自研 HealthKit 插件）为准。

---

## 第 1 步：部署 Nightscout

Nightscout 是一个开源的血糖数据云平台（[GitHub](https://github.com/nightscout/cgm-remote-monitor)），Shuggah 的"跟随模式"从它读数据。

### 部署方式选择（国内可用性考虑）

| 方式 | 适合 | 备案 | 成本 |
|---|---|---|---|
| **家里 NAS / 树莓派 / 旧电脑 + Docker + 内网穿透**（推荐） | 有 NAS 或树莓派 | 不需要 | 电费 + 穿透免费版 |
| 国外 VPS（RackNerd / Hetzner 等） | 没有本地设备 | 不需要 | ¥60–100/年 |
| 国内云服务器 | — | 需 ICP 备案（80/443 端口） | 折腾，不推荐 |

### Docker 部署（NAS/树莓派/VPS 通用）

写一个 `docker-compose.yml`：

```yaml
version: "3"
services:
  mongo:
    image: mongo:6
    restart: always
    volumes:
      - mongo-data:/data/db
  nightscout:
    image: nightscout/cgm-remote-monitor:latest
    restart: always
    depends_on:
      - mongo
    ports:
      - "8080:1337"          # 本机 8080，穿透时也映射 8080
    environment:
      MONGO_CONNECTION: mongodb://mongo:27017/nightscout
      API_SECRET: "请改成至少32位随机字符串"   # ⚠️ 记住它，后面要用
      DISPLAY_UNITS: mmol/L
      ENABLE: careportal,delta,errorcodes
volumes:
  mongo-data:
```

启动：`docker compose up -d`，然后浏览器访问 `http://本机IP:8080` 应能看到 Nightscout 页面。

### 内网穿透（只有 NAS/树莓派本地部署才需要）

- 用 [cpolar](https://www.cpolar.com/)（免费版够用）或花生壳，把本机 8080 映射成一个公网 HTTPS 地址，例如 `https://xxxx.cpolar.top`。
- 之后所有 URL 都用这个公网地址。

### 创建一个 API Token（供快捷指令上传用）

打开 Nightscout 网页 → **Admin Tools（管理工具）** → **API Token** → 新建：
- 名称随意（如 `ottai-bridge`）
- 勾选角色：`entries`、`readable`
- 保存后会得到一个形如 `ottai-bridge-xxxxxxxx` 的 token 字符串 → **记住它**

> 快捷指令用它上传血糖；不暴露你的主 API_SECRET。

---

## 第 2 步：搭建快捷指令（上传器）

### 2.1 先做一个"上传单条血糖"的快捷指令

用「快捷指令」App 新建一个快捷指令（**不是**自动化，先做可手动运行的基础指令），命名为 `上传欧态血糖`，按顺序加动作：

| # | 动作（英文/中文） | 设置 |
|---|---|---|
| 1 | Get Health Sample（获取健康样本） | Type: **Blood Glucose**；Data Type: **Most Recent** |
| 2 | If（如果） | 变量：上一步结果 **≥ 60**（说明是 mg/dL，直接用） |
| 3 | Text（文本） | 变量：上一步结果（数值，不做转换） |
| 4 | Otherwise（否则） | — |
| 5 | Calculate（计算）/ Text | 上一步结果 × 18.016（说明已是 mmol/L，转回 mg/dL） |
| 6 | End If（结束如果） | — |
| 7 | Text（文本） | 拼接 JSON：`[{"type":"sgv","date":<当前时间毫秒>,"dateString":"<ISO时间>","sgv":<血糖>,"device":"OttaiBridge"}]`<br>（用"文本"动作拼，日期变量用 `Current Date` + 格式化动作） |
| 8 | Get Contents of URL（获取 URL 内容） | Method: **POST**；URL：`https://你的Nightscout地址/api/v1/entries?token=ottai-bridge-xxxx`；Headers: `Content-Type: application/json`；Body: **File/Request Body** → 上一步的 JSON 文本 |

> 关于单位：HealthKit 内部统一按 mg/dL 存储，快捷指令拿到的通常是 mg/dL（60–400 量级）。上面第 2–6 步做了兼容处理。Nightscout 端用 `DISPLAY_UNITS: mmol/L` 负责显示转换。

手动点一下运行，然后验证（见第 4 步）。没问题再进行 2.2。

### 2.2 建 12 个"每 5 分钟"的自动化

iOS 快捷指令的"时间"自动化只能每小时重复，所以用**12 个自动化错开分钟数**实现每 5 分钟一次：

| 自动化 | 时间 |
|---|---|
| 自动化 1 | 每小时 **:00** |
| 自动化 2 | 每小时 **:05** |
| 自动化 3 | 每小时 **:10** |
| … | … |
| 自动化 12 | 每小时 **:55** |

每个自动化的创建步骤：

1. 自动化 → 新建 → **特定时间（Time of Day）**
2. 时间选 `:00`（第 2 个选 `:05`，以此类推）；**Repeat（重复）选 Every Hour（每小时）**；运行方式选 **立即运行（Run Immediately）**，关闭"运行前询问"
3. 动作：添加"运行快捷指令（Run Shortcut）"→ 选择 `上传欧态血糖`
4. 关闭"运行时通知（Notify When Run）"（可选，减少打扰）

> 12 个都建好后，实际效果是每 5 分钟跑一次上传。iOS 的定时自动化**不保证精确到秒/分**（可能延迟 1–3 分钟），对 CGM（本身 5 分钟一个新值）完全够用。
>
> 备选做法：如果你不想建 12 个，可以退而求其次每 15 分钟（4 个自动化）——数据稀疏些，闭环也能跑，只是反应慢一点。

### 2.3（可选）去重：避免重复上传同一条

欧态每 5 分钟一个新值，和轮询周期相同，偶尔会读到同一条重复上传。Nightscout 不崩溃但会多点垃圾数据。简单去重：

- 在快捷指令开头：`Get File`（从 iCloud Drive/我的 iPhone 读取 `last_sgv.txt`，存上次的 `dateString`）
- 若当前日期与文件相同 → `Stop and Output`（结束）
- 上传成功后在结尾：`Save File`（把本次 `dateString` 写回 `last_sgv.txt`）

> 第一版可以不做去重，跑几天看 Nightscout 数据是否正常再决定。

---

## 第 3 步：Shuggah 跟随模式接入

1. iPhone 安装 **Shuggah**（[TestFlight](https://testflight.apple.com/join/SsUhF4ub) 或 App Store 搜 Shuggah）
2. 打开后选 **Follower（跟随）模式** → 填入你的 Nightscout 公网 URL 和 **API_SECRET**（第 1 步里设的那个）
3. 等 1–2 分钟，应能看到血糖曲线
4. 之后 Loop 通过社区补丁（[Loop and Learn](https://www.loopandlearn.org/) 的 xDrip4iOS 集成补丁）把 Shuggah 作为 CGM 数据源接入 Loop——这一步放到你 fork Loop 时再做，方案 B 先验证"数据能到 iPhone"即可

---

## 第 4 步：验证（按顺序）

1. **Nightscout 通**：浏览器打开你的 Nightscout 公网地址，能看到页面
2. **Token 可用**：终端执行（把值换成你自己的）：
   ```bash
   curl -X POST "https://你的地址/api/v1/entries?token=ottai-bridge-xxxx" \
     -H "Content-Type: application/json" \
     -d '[{"type":"sgv","date":1699999999999,"dateString":"2025-08-16T10:00:00.000Z","sgv":120,"device":"Test"}]'
   ```
   返回 `[]` 或 200 即成功，Nightscout 页面上应出现一个 120 的点
3. **快捷指令手动跑通**：运行 `上传欧态血糖`，Nightscout 出现新点（当前真实血糖）
4. **自动化跑通**：等一个 :00/:05 触发，确认 Nightscout 每 5 分钟有新点
5. **Shuggah 出曲线**：跟随模式下能看到连续曲线

---

## 已知限制与兜底

| 限制 | 说明 | 兜底 |
|---|---|---|
| 定时执行不精确 | 可能延迟 1–3 分钟 | CGM 5 分钟粒度，可接受 |
| 耗电 | 每天 288 次轻量读写 | 可降为 15 分钟档（96 次） |
| 后台被杀 | 极少数情况下自动化不触发 | 重开一次自动化开关；长期方案 A 用系统后台任务更稳 |
| 无方向趋势（trend arrow） | 快捷指令不传方向，Nightscout 无箭头 | 不影响闭环基础剂量计算 |

**长期升级路径**：本方案验证通过后，把"健康读取 + 上传"逻辑搬进一个自研小 App（用 BGTaskScheduler 后台任务，比快捷指令可靠）或直接做方案 A 的 HealthKit 插件喂 Loop。
