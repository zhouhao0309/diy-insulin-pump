/*
 * safety_protocol.h — 与安全 MCU（ATtiny85）的 UART 握手（SR-01/02/03 核心）
 *
 * 帧格式（与 DESIGN.md 6.4 一致，固定 8 字节）：
 *   [0xAA][0x55][CMD][P1][P2][CRC8][0x00][0x0D]
 *
 * CMD：
 *   0x01 剂量请求   P1P2 = 剂量（0.01U 为单位，u16 BE）→ 回 0x81 允许 / 0x82 拒绝并锁存
 *   0x02 心跳       P1 = 主控运行计数低字节
 *   0x03 剂量完成   P1P2 = 本次步数（审计用）
 *   0x04 状态查询   → 回 0x80 + 状态字节
 *
 * 安全规则：任何剂量请求无应答/超时/被拒绝 → 本次输注禁止执行（SR-01）。
 */
#ifndef SAFETY_PROTOCOL_H
#define SAFETY_PROTOCOL_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 安全 MCU 状态位（回 0x04 查询时） */
#define SAFETY_STAT_POWER_ON   (1u << 0)  /* 电机电源当前闭合 */
#define SAFETY_STAT_LATCHED    (1u << 1)  /* 已锁存断电（需物理复位解除） */
#define SAFETY_STAT_WATCHDOG   (1u << 2)  /* 曾触发看门狗 */

/* 初始化 UART（默认 UART1，可在本文件顶部改引脚）。返回 true=驱动安装成功 */
bool safety_init(void);

/* 主循环周期调用（建议每 500ms），向安全 MCU 发心跳；超时返回 false */
bool safety_heartbeat(void);

/*
 * 请求一次剂量（dose_cu = 剂量，厘单位，1U=100）。
 * 返回 true 且 *granted=true  → 安全 MCU 允许，电机电源已闭合，可执行输注
 * 返回 true 且 *granted=false → 安全 MCU 拒绝（超限），且已锁存断电
 * 返回 false                 → 通信失败/超时，禁止输注
 */
bool safety_request_dose(uint16_t dose_cu, bool *granted);

/* 输注完成后上报步数（审计）。 */
void safety_dose_complete(uint16_t steps);

/* 查询安全 MCU 状态位 */
bool safety_query_status(uint8_t *status);

#ifdef __cplusplus
}
#endif

#endif /* SAFETY_PROTOCOL_H */
