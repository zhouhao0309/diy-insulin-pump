/*
 * app_main.c — 初始化与主循环（接线层）
 *
 * 启动顺序（安全优先）：
 *   1. flash_store_init / dose_tracker_load —— 失败 → LOCKOUT，绝不停留在未知状态
 *   2. safety_init（安全 MCU 握手）
 *   3. 硬件：motor / sensors / power / alarm / ble_service
 *   4. 主循环：安全 MCU 心跳 + 状态检查 + 周期持久化
 */
#include <string.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_timer.h"

#include "flash_store.h"
#include "dose_tracker.h"
#include "safety_protocol.h"
#include "state_machine.h"
#include "motor.h"
#include "sensors.h"
#include "power.h"
#include "ble_service.h"
#include "alarm.h"

static const char *TAG = "app_main";

#define HEARTBEAT_MS        500u
#define DOSE_SYNC_MS        10000u   /* 周期持久化（掉电保护点） */

void app_main(void)
{
    ESP_LOGI(TAG, "=== insulin pump firmware (skeleton) ===");

    /* 1. 持久化 + 剂量状态恢复：失败即 LOCKOUT（SR-04/05） */
    if (!flash_store_init() || !dose_tracker_load()) {
        ESP_LOGE(TAG, "dose state unrecoverable -> LOCKOUT");
        state_machine_handle_event(EV_CORRUPT_STATE);
        while (1) {
            vTaskDelay(pdMS_TO_TICKS(1000)); /* 永久锁定，仅物理复位 */
        }
    }

    /* 2. 安全 MCU 握手 */
    if (!safety_init()) {
        ESP_LOGE(TAG, "safety MCU init failed -> LOCKOUT");
        state_machine_handle_event(EV_SAFETY_FAULT);
        while (1) {
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
    }

    /* 3. 硬件外设（失败仅告警，由上层状态机约束行为） */
    motor_init();
    sensors_init();
    power_init();
    alarm_init();
    ble_service_init();

    state_machine_init();

    uint32_t last_sync = 0;

    while (1) {
        /* 安全 MCU 心跳（SR-08：主控 500ms 无心跳 → 安全 MCU 断电） */
        if (!safety_heartbeat()) {
            ESP_LOGW(TAG, "safety heartbeat lost");
            state_machine_handle_event(EV_SAFETY_FAULT);
        }

        /* 周期持久化剂量状态 */
        uint32_t now_ms = (uint32_t)(esp_timer_get_time() / 1000ULL);
        if (now_ms - last_sync >= DOSE_SYNC_MS) {
            dose_tracker_sync();
            last_sync = now_ms;
        }

        /* 堵管检查（骨架：力传感器就绪后启用，SR-06） */
        /* TODO(M1): if (sensors_read_force_grams() > OCCLUSION_THRESHOLD_G) { alarm_raise(ALARM_CRIT, ALARM_CODE_OCCLUSION); state_machine_handle_event(EV_ALARM_RECOVERABLE); } */

        /* 电量分级（SR-07） */
        if (power_get_level() == POWER_CRITICAL) {
            alarm_raise(ALARM_CRIT, ALARM_CODE_LOW_BATTERY);
            state_machine_handle_event(EV_SAFETY_FAULT); /* 保守：临界电量直接锁定 */
        }

        vTaskDelay(pdMS_TO_TICKS(100));
    }
}
