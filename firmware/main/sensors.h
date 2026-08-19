/*
 * sensors.h — 传感器接口（骨架）
 *   力传感器（HX711，堵管检测 SR-06）
 *   限位开关（归零/末端，SR-09）
 *   编码器（失步检测）
 */
#ifndef SENSORS_H
#define SENSORS_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

bool sensors_init(void);

/* 推杆推力（克）。堵管时异常升高，由上层按阈值判定（SR-06）。 */
float sensors_read_force_grams(void);

/* 限位状态 */
bool sensors_limit_home_pressed(void);
bool sensors_limit_end_pressed(void);

/* 编码器计数（自启动），用于电机闭环校验 */
int32_t sensors_encoder_count(void);

/* 编码器清零（回零时调用） */
void sensors_encoder_reset(void);

#ifdef __cplusplus
}
#endif

#endif /* SENSORS_H */
