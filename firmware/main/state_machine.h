/*
 * state_machine.h — 泵状态机（SR-05/10 相关）
 *
 * 状态：
 *   LOCKOUT  任何安全事件/固件不一致 → 永久锁定，仅物理复位（拔电重插）可解除
 *   IDLE     待命（无基础率、无大剂量）
 *   PRIMING  灌注/排气（活塞归零+预走）
 *   RUNNING  基础率输注中
 *   BOLUS    大剂量执行中
 *   PAUSED   暂停（可恢复；恢复后不补打暂停期间剂量，SR-05）
 *   ALARM    可恢复异常（堵管/低电等），处理后回 IDLE
 */
#ifndef STATE_MACHINE_H
#define STATE_MACHINE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    SM_LOCKOUT = 0,
    SM_IDLE,
    SM_PRIMING,
    SM_RUNNING,
    SM_BOLUS,
    SM_PAUSED,
    SM_ALARM,
    SM_STATE_COUNT
} sm_state_t;

typedef enum {
    EV_NONE = 0,
    EV_START_PRIME,      /* 进入灌注 */
    EV_PRIME_DONE,       /* 灌注完成 */
    EV_START_BASAL,      /* 开始基础率 */
    EV_STOP_BASAL,       /* 停止基础率 */
    EV_START_BOLUS,      /* 开始大剂量 */
    EV_BOLUS_DONE,       /* 大剂量完成 */
    EV_PAUSE,            /* 暂停 */
    EV_RESUME,           /* 恢复（不补打） */
    EV_ALARM_RECOVERABLE,/* 可恢复异常（堵管解除等） */
    EV_SAFETY_FAULT,     /* 安全事件 → LOCKOUT（不可恢复） */
    EV_CORRUPT_STATE     /* 剂量状态损坏 → LOCKOUT */
} sm_event_t;

/* 初始化（强制回 IDLE 并记录原因） */
void state_machine_init(void);

/* 事件驱动。返回新状态。 */
sm_state_t state_machine_handle_event(sm_event_t ev);

sm_state_t state_machine_get_state(void);

const char *state_machine_state_name(sm_state_t s);

/* 上次进入 LOCKOUT 的原因码（便于排查，存 RAM） */
uint32_t state_machine_last_fault(void);

#ifdef __cplusplus
}
#endif

#endif /* STATE_MACHINE_H */
