/*
 * alarm.h — 报警分级与双通道（SR-11）
 *
 * 级别：INFO（手机通知）/ WARN（蜂鸣+通知）/ CRIT（连续蜂鸣+通知+倾向停机）
 * 通道：本地声光（蜂鸣器 PWM）+ BLE Notify（→ iPhone）
 */
#ifndef ALARM_H
#define ALARM_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    ALARM_INFO = 0,
    ALARM_WARN,
    ALARM_CRIT
} alarm_level_t;

/* 代码示例（自定义） */
#define ALARM_CODE_OCCLUSION    0x01
#define ALARM_CODE_LOW_BATTERY  0x02
#define ALARM_CODE_EMPTY        0x03
#define ALARM_CODE_SAFETY_LATCH 0x04
#define ALARM_CODE_MOTOR_STALL  0x05

bool alarm_init(void);

/* 触发报警（会同时走本地声光与 BLE notify） */
void alarm_raise(alarm_level_t level, uint32_t code);

/* 清除指定代码的报警 */
void alarm_clear(uint32_t code);

/* 是否有 CRIT 级报警未解除（上层据此决定停机） */
bool alarm_has_critical(void);

#ifdef __cplusplus
}
#endif

#endif /* ALARM_H */
