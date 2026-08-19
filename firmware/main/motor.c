/*
 * motor.c — 步进电机占位实现
 *
 * TODO(M1)：
 *   - 用 RMT 或 MCPWM 生成精确脉冲（GPIO 忙等只适合原型验证）
 *   - 梯形加减速曲线
 *   - 编码器闭环：每次 step 后比对 PCNT 计数，偏差超阈值 → 失步报警
 *   - 换向背隙补偿（DESIGN.md 4.3 精度风险点）
 */
#include "motor.h"

#include "esp_log.h"
#include "driver/gpio.h"

static const char *TAG = "motor";

#define MOTOR_STEP_GPIO GPIO_NUM_4
#define MOTOR_DIR_GPIO  GPIO_NUM_5
#define MOTOR_EN_GPIO   GPIO_NUM_6

static int32_t s_steps_since_home = 0;
static bool s_homed = false;

bool motor_init(void)
{
    gpio_config_t io = {
        .pin_bit_mask = (1ULL << MOTOR_STEP_GPIO) | (1ULL << MOTOR_DIR_GPIO) | (1ULL << MOTOR_EN_GPIO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    esp_err_t err = gpio_config(&io);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "gpio_config: %s", esp_err_to_name(err));
        return false;
    }
    gpio_set_level(MOTOR_EN_GPIO, 1); /* 使能（极性按驱动板定义调整） */
    gpio_set_level(MOTOR_DIR_GPIO, 0);
    gpio_set_level(MOTOR_STEP_GPIO, 0);
    ESP_LOGI(TAG, "motor gpio ready");
    return true;
}

int32_t motor_move_steps(int32_t steps)
{
    if (!s_homed) {
        ESP_LOGW(TAG, "move requested before homing");
        return 0;
    }
    gpio_set_level(MOTOR_DIR_GPIO, steps >= 0 ? 1 : 0);
    uint32_t n = (uint32_t)(steps < 0 ? -steps : steps);

    /* TODO(M1): 替换为 RMT/MCPWM + 加减速；当前为原型占位（忙等） */
    for (uint32_t i = 0; i < n; i++) {
        gpio_set_level(MOTOR_STEP_GPIO, 1);
        esp_rom_delay_us(100);
        gpio_set_level(MOTOR_STEP_GPIO, 0);
        esp_rom_delay_us(100);
    }
    s_steps_since_home += steps;
    return steps;
}

bool motor_home(void)
{
    /* TODO(M1): 向归零限位慢速移动，等 GPIO 中断，置零计数 */
    s_steps_since_home = 0;
    s_homed = true;
    return true;
}

void motor_stop(void)
{
    gpio_set_level(MOTOR_STEP_GPIO, 0);
    gpio_set_level(MOTOR_EN_GPIO, 0); /* 失能（安全事件时断电） */
    ESP_LOGW(TAG, "motor stopped");
}

int32_t motor_get_steps_since_home(void)
{
    return s_steps_since_home;
}

bool motor_is_homed(void)
{
    return s_homed;
}
