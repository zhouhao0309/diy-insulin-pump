/*
 * motor.h — 步进电机控制（骨架）
 *
 * 完整实现方向（DESIGN.md 4.x）：RMT/MCPWM 生成脉冲 + 梯形加减速 +
 * 编码器闭环校验（目标步数 vs 实际步数）。骨架仅提供接口与占位实现。
 */
#ifndef MOTOR_H
#define MOTOR_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 初始化电机 GPIO（STEP/DIR/EN）。 */
bool motor_init(void);

/* 移动指定步数（正=前进推药，负=回退）。阻塞执行；返回实际执行步数。 */
int32_t motor_move_steps(int32_t steps);

/* 回零：向归零限位移动，触发后复位内部计数。 */
bool motor_home(void);

/* 立即停机（堵管/安全事件时调用）。 */
void motor_stop(void);

/* 自归零后累计步数（用于剂量换算，1 步体积见 DESIGN.md 4.3 计算） */
int32_t motor_get_steps_since_home(void);

bool motor_is_homed(void);

#ifdef __cplusplus
}
#endif

#endif /* MOTOR_H */
