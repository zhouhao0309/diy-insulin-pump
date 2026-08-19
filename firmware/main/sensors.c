/*
 * sensors.c — 传感器占位实现
 *
 * TODO(M1)：
 *   - HX711：GPIO 位驱动（DOUT/SCK）读 24 位，多次采样滤波后转克
 *   - 编码器：ESP-IDF PCNT 外设（v5 API: pcnt_new_unit/pcnt_new_channel...）
 *   - 限位：GPIO 中断 + 消抖
 */
#include "sensors.h"

#include "esp_log.h"
#include "driver/gpio.h"

static const char *TAG = "sensors";

#define LIMIT_HOME_GPIO GPIO_NUM_8
#define LIMIT_END_GPIO  GPIO_NUM_9

bool sensors_init(void)
{
    gpio_config_t io = {
        .pin_bit_mask = (1ULL << LIMIT_HOME_GPIO) | (1ULL << LIMIT_END_GPIO),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE, /* 常闭型限位按需调整 */
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    esp_err_t err = gpio_config(&io);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "gpio_config: %s", esp_err_to_name(err));
        return false;
    }
    ESP_LOGI(TAG, "sensors gpio ready");
    return true;
}

float sensors_read_force_grams(void)
{
    /* TODO(M1): HX711 驱动 */
    return 0.0f;
}

bool sensors_limit_home_pressed(void)
{
    return gpio_get_level(LIMIT_HOME_GPIO) == 0; /* 低有效，按实际接线调整 */
}

bool sensors_limit_end_pressed(void)
{
    return gpio_get_level(LIMIT_END_GPIO) == 0;
}

int32_t sensors_encoder_count(void)
{
    /* TODO(M1): PCNT 外设 */
    return 0;
}

void sensors_encoder_reset(void)
{
    /* TODO(M1): pcnt_unit_clear_count */
}
