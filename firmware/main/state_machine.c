/*
 * state_machine.c — 泵状态机实现（表驱动）
 *
 * 安全语义：
 *   - 一切 EV_SAFETY_FAULT / EV_CORRUPT_STATE → LOCKOUT，且 LOCKOUT 不接受任何事件（
 *     除了未来的物理复位），杜绝"自动恢复继续输注"
 *   - PAUSED → RESUME 不补打暂停期间剂量（SR-05）
 */
#include "state_machine.h"

#include "esp_log.h"

static const char *TAG = "state_machine";

static sm_state_t s_state = SM_IDLE;
static uint32_t s_fault_code = 0;

static const char *const s_names[SM_STATE_COUNT] = {
    "LOCKOUT", "IDLE", "PRIMING", "RUNNING", "BOLUS", "PAUSED", "ALARM"
};

const char *state_machine_state_name(sm_state_t s)
{
    if (s >= SM_STATE_COUNT) {
        return "?";
    }
    return s_names[s];
}

void state_machine_init(void)
{
    s_state = SM_IDLE;
    s_fault_code = 0;
    ESP_LOGI(TAG, "state=IDLE");
}

sm_state_t state_machine_get_state(void)
{
    return s_state;
}

uint32_t state_machine_last_fault(void)
{
    return s_fault_code;
}

sm_state_t state_machine_handle_event(sm_event_t ev)
{
    if (ev == EV_SAFETY_FAULT || ev == EV_CORRUPT_STATE) {
        s_state = SM_LOCKOUT;
        s_fault_code = (uint32_t)ev;
        ESP_LOGE(TAG, "LOCKOUT (fault=%u)", (unsigned)ev);
        return s_state;
    }

    if (s_state == SM_LOCKOUT) {
        /* 锁定后忽略一切（除物理复位外无解） */
        return s_state;
    }

    switch (s_state) {
    case SM_IDLE:
        if (ev == EV_START_PRIME)      s_state = SM_PRIMING;
        else if (ev == EV_START_BASAL) s_state = SM_RUNNING;
        else if (ev == EV_START_BOLUS) s_state = SM_BOLUS;
        break;
    case SM_PRIMING:
        if (ev == EV_PRIME_DONE) s_state = SM_IDLE;
        else if (ev == EV_PAUSE) s_state = SM_PAUSED;
        break;
    case SM_RUNNING:
        if (ev == EV_STOP_BASAL) s_state = SM_IDLE;
        else if (ev == EV_PAUSE) s_state = SM_PAUSED;
        else if (ev == EV_START_BOLUS) s_state = SM_BOLUS;
        else if (ev == EV_ALARM_RECOVERABLE) s_state = SM_ALARM;
        break;
    case SM_BOLUS:
        if (ev == EV_BOLUS_DONE) s_state = SM_IDLE;
        else if (ev == EV_PAUSE) s_state = SM_PAUSED;
        else if (ev == EV_ALARM_RECOVERABLE) s_state = SM_ALARM;
        break;
    case SM_PAUSED:
        /* 恢复后回 IDLE（不自动续打），若之前是 RUNNING 需由上层决定是否重启基础率 */
        if (ev == EV_RESUME) s_state = SM_IDLE;
        break;
    case SM_ALARM:
        if (ev == EV_ALARM_RECOVERABLE) s_state = SM_IDLE;
        break;
    default:
        break;
    }

    ESP_LOGI(TAG, "ev=%d -> %s", (int)ev, state_machine_state_name(s_state));
    return s_state;
}
