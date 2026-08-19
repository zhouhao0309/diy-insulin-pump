/*
 * power.h — 电源与电量分级（SR-07）
 *
 *   >=20% : 正常
 *   10-20%: WARN（提醒）
 *   5-10% : NO_BOLUS（禁止大剂量）
 *   <5%   : CRITICAL（强制停止基础率并报警）
 */
#ifndef POWER_H
#define POWER_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    POWER_OK = 0,
    POWER_WARN,
    POWER_NO_BOLUS,
    POWER_CRITICAL
} power_level_t;

bool power_init(void);

/* 电量百分比（0-100） */
uint8_t power_get_percent(void);

float power_get_voltage(void);

/* 依据 SR-07 分级 */
power_level_t power_get_level(void);

#ifdef __cplusplus
}
#endif

#endif /* POWER_H */
