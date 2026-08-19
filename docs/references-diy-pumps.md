# 参考资料：别人怎么自造胰岛素泵（调研 2025-08-16）

> 调研目的：为自研泵 V1 找可借鉴的开源项目与设计思路。
> 结论先行：**有一个国产项目和我们架构几乎一致**，且所有项目都证实了"丝杆电机 + 储药器 + 步进驱动"这条路可行；同时它们的共同短板（无独立安全互锁）正好是**我们双 MCU 设计的优势**。

---

## 1. 直接相关项目

### ① feelingmecn-hub/open-insulin-pump（国产，最相关 ⭐）
- 地址：https://github.com/feelingmecn-hub/open-insulin-pump
- 定位：开源闭环胰岛素泵教学原型（**明确声明严禁人体使用**）
- 规格：
  - 主控 **ESP32-C6** + 1.47" LCD
  - **SM2012 线性步进执行器**（丝杆一体式电机，12V）—— **印证我们清单里的"丝杆一体式电机"选型**
  - 驱动 **DRV8825**（1/32 细分，硬件焊死）
  - **INA226 电流/电压监测**（堵转/丢步检测）—— 注意：他们用**电机电流**检测堵管，不是力传感器！
  - 3S 锂电池（11.1V）+ BMS
  - **BLE 模拟 Dana-i 泵协议**（GATT FFF0/FFF1/FFF2 + Dana CRC + 两级加密）对接 AAPS 闭环
  - 储药器：标准 **3mL 注射器型储药器**（丹纳 PH300 / 优泵 CY-13 兼容，300U）
- 可借鉴：
  - 仓库里有 **PCB 设计指南**（DRV8825/INA226/按键网表）、**SM2012 数据手册**、**AAPS 联调验证清单**——直接读
  - INA226 电流检测 → 我们堵管检测的**备选方案**（比力传感器省机械件，见第 3 节）
  - 他们的警告信息也印证了：**无独立硬件互锁是这些 DIY 项目的通病**，我们的双 MCU 设计正是补这个短板

### ② python35/IINTS（Raspberry Pi Pico）
- 地址：https://github.com/python35/IINTS
- MicroPython + Pico + 步进电机 + OLED + **3D 打印外壳 STL**（开源）
- 作者是 13 年糖龄的 T1D，2024 年作为学习项目，获过奖
- 可借鉴：3D 打印壳体的设计参考、MicroPython 快速原型思路（我们走 ESP-IDF 更正式）

### ③ Tinokudaiishe/PATCH-PUMP-FOR-AUTOMATED-INSULIN-DELIVERY
- 地址：https://github.com/Tinokudaiishe/PATCH-PUMP-FOR-AUTOMATED-INSULIN-DELIVERY
- ATmega 步进电机泵原型（贴敷式尝试），学生项目，参考价值中等

## 2. 学术/工程论文

### ④ Design of an open source ultra low cost insulin pump
- 地址：https://www.sciencedirect.com/science/article/pii/S2468067222001201
- 坎特伯雷大学，开源超低成本胰岛素泵，含**临床验证**（同行评审）
- 可借鉴：低成本机械方案与精度测试方法（M1 测试计划的参考）

### ⑤ Ultra-low-cost insulin pump 临床验证（PMC9679028）
- 地址：https://pmc.ncbi.nlm.nih.gov/articles/PMC9679028/
- 配套论文：低成本泵的临床验证数据

### ⑥ 便携式胰岛素泵的研制（中文硕士论文，万方）
- 地址：https://d.wanfangdata.com.cn/thesis/Y526829
- 国内学位论文，泵机构设计参考（中文，可细读机械部分）

## 3. 对我们设计的启示（调研结论）

| 设计点 | 我们的方案 | 调研发现 | 结论 |
|---|---|---|---|
| 执行机构 | 丝杆一体式电机 + 注射器 | SM2012 丝杆执行器 + 3mL 储药器 | ✅ 一致，选型被印证 |
| 堵管检测 | 力传感器（HX711） | 他们用 **INA226 电流监测** | ⚠️ 电流检测免去机械件，**建议纳入备选**（可两者都试） |
| 电机驱动 | TMC2209 | 他们用 DRV8825（1/32 焊死） | 两者皆可；DRV8825 更便宜简单 |
| 闭环对接 | Loop PumpManager（自研） | 他们模拟 **Dana-i 协议**对接 AAPS | 思路相同（模仿真实泵协议），我们对接 Loop 走 PumpManager 插件 |
| 安全冗余 | **双 MCU 互锁（ATtiny85）** | 所有 DIY 项目**都没有独立互锁** | ✅ 我们是加分项，继续保持 |
| 储药器 | 1mL 注射器起步 | 3mL 丹纳兼容储药器（300U） | ⚠️ M1 后可升级 3mL 储药器，减少换药频率 |

## 4. 采购清单更新建议（基于调研）

- **新增**：INA226 电流监测模块（¥10–15，立创/淘宝搜 `INA226 模块 I2C`）——堵管检测备选
- **电机关键词更新**：`丝杆步进电机 线性执行器 12V` 或参考 SM2012 规格（[数据手册](https://github.com/feelingmecn-hub/open-insulin-pump/blob/main/SM2012.pdf)）
- **储药器**：M1 用 1mL 起步验证，M2+ 评估 3mL 储药器（丹纳 PH300 兼容，300U/支，换药频率低 3 倍）

## 5. 安全提醒（重要）

- 以上所有 DIY 项目（含我们自己的）**均未获监管认证，严禁用于人体**——包括它们的作者自己在内都这么声明
- 它们普遍"无独立安全互锁"，我们的 ATtiny85 物理断电设计是更严谨的选择，**不要因为"别人没做"就砍掉**
- 测试一律用生理盐水，门禁按 `DESIGN.md` 第 10 章执行
