/*
 * power.c — 电源占位实现
 *
 * TODO(M1)：MAX17048（I2C）优先；ADC 分压作为后备。
 * 当前占位：返回固定值 100（待硬件联调）。
 */
#include "power.h"

#include "esp_log.h"

static const char *TAG = "power";

bool power_init(void)
{
    ESP_LOGI(TAG, "power init (stub)");
    return true;
}

uint8_t power_get_percent(void)
{
    /* TODO(M1): 读 MAX17048 或 ADC */
    return 100;
}

float power_get_voltage(void)
{
    return 4.2f; /* TODO(M1) */
}

power_level_t power_get_level(void)
{
    uint8_t pct = power_get_percent();
    if (pct >= 20) return POWER_OK;
    if (pct >= 10) return POWER_WARN;
    if (pct >= 5)  return POWER_NO_BOLUS;
    return POWER_CRITICAL;
}
