/*
 * alarm.c — 报警占位实现
 * TODO：蜂鸣器 PWM（LEDC）+ BLE notify 回调接线（ble_service 提供 alarm_notify()）
 */
#include "alarm.h"

#include "esp_log.h"

static const char *TAG = "alarm";

static bool s_critical_active = false;

bool alarm_init(void)
{
    ESP_LOGI(TAG, "alarm init (stub)");
    return true;
}

void alarm_raise(alarm_level_t level, uint32_t code)
{
    ESP_LOGW(TAG, "ALARM level=%d code=0x%02x", (int)level, (unsigned)code);
    if (level == ALARM_CRIT) {
        s_critical_active = true;
    }
    /* TODO: 蜂鸣器鸣叫 + ble_service 发送 Alarm notify */
}

void alarm_clear(uint32_t code)
{
    ESP_LOGI(TAG, "clear code=0x%02x", (unsigned)code);
    /* TODO: 按 code 关闭对应报警；若 CRIT 全部解除则 s_critical_active=false */
}

bool alarm_has_critical(void)
{
    return s_critical_active;
}
