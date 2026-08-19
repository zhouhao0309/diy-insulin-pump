# 自研胰岛素泵 —— ESP32 固件骨架

> 对应 `DESIGN.md` 第 6 章（固件设计）。当前为**骨架版本**：核心安全逻辑（剂量追踪、Flash 持久化、安全 MCU 握手、状态机）已实现，硬件相关模块（电机/传感器/BLE）为接口 + 占位实现。
>
> ⚠️ **本固件未经任何测试，禁止用于真实胰岛素输注。** 必须完成 `DESIGN.md` 第 10 章全部测试门禁后才能接触胰岛素。

## 目录结构

```
firmware/
├── CMakeLists.txt          # ESP-IDF 工程入口
├── sdkconfig.defaults      # 默认配置（BLE/NVS/日志）
├── main/
│   ├── CMakeLists.txt
│   ├── app_main.c          # 初始化与主循环（接线）
│   ├── state_machine.c     # 泵状态机（LOCKOUT/IDLE/RUNNING/...）
│   ├── dose_tracker.c      # 剂量追踪（µL 整数累计，永不失忆）
│   ├── flash_store.c       # Flash 双槽持久化 + CRC32（SR-04 核心）
│   ├── safety_protocol.c   # 与安全 MCU 的 UART 握手（SR-01 核心）
│   ├── motor.c             # 步进电机（骨架）
│   ├── sensors.c           # 力传感器/限位/编码器（骨架）
│   ├── power.c             # 电量分级降级（骨架）
│   ├── ble_service.c       # BLE GATT 服务（骨架，NimBLE）
│   └── alarm.c             # 报警分级（骨架）
└── safety_mcu/
    └── attiny85_safety.ino # 安全 MCU 固件（ATtiny85/Digispark，独立评审）
```

## 前置条件与构建

1. 安装 **ESP-IDF v5.x**（[官方安装文档](https://docs.espressif.com/projects/esp-idf/zh_CN/latest/esp32s3/get-started/)）
2. 进入本目录，source 环境后执行：

```bash
idf.py set-target esp32s3     # 目标芯片
idf.py build                  # 编译
idf.py -p /dev/tty.usbmodem* flash monitor   # 烧录（硬件到位后）
```

> 骨架目前**未经编译验证**（需要 ESP-IDF 工具链），首次编译报错属预期，按报错迭代即可。编译验证放在 M1 里程碑与硬件联调时进行。

## 模块职责（对应 DESIGN.md 安全需求）

| 模块 | 职责 | 对应 SR |
|---|---|---|
| `flash_store` | 剂量状态双槽持久化，写前/读后 CRC32 校验，启动时取"两槽一致"者 | SR-04 |
| `dose_tracker` | 已输注量整数累计（µL），每次电机步进后更新并周期持久化 | SR-04 |
| `safety_protocol` | 每次剂量前向安全 MCU 发送请求帧，无应答/拒绝则禁止执行 | SR-01/02/03 |
| `state_machine` | 状态机；任何安全事件 → LOCKOUT（需物理复位） | SR-05/10 |
| `motor` / `sensors` | 电机运动、堵管力检测、限位、编码器（骨架） | SR-06/09 |
| `power` | 电量分级：20% 提醒 / 10% 禁大剂量 / 5% 停基础率 | SR-07 |
| `ble_service` | GATT 服务（Status/DoseCommand/DoseAck/Config/Alarm） | — |
| `alarm` | INFO/WARN/CRIT 三级，泵端声光 + BLE 双通道 | SR-11 |

## 待办（骨架 vs 完整实现）

- [ ] 电机：RMT/MCPWM 精确脉冲 + 梯形加减速 + 编码器闭环（当前为 GPIO 占位）
- [ ] 力传感器：HX711 驱动（当前占位返回 0）
- [ ] 编码器：PCNT 外设（当前占位）
- [ ] BLE：NimBLE 完整服务 + cJSON 载荷（当前占位 handler）
- [ ] 后台看门狗双 MCU 心跳周期参数整定
- [ ] 单元测试（flash_store / dose_tracker / safety_protocol 可在主机上编译测试）
