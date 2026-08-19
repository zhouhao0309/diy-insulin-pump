/*
 * dose_tracker.c — 剂量追踪实现
 */
#include "dose_tracker.h"

#include "esp_log.h"
#include "esp_timer.h"

#include "flash_store.h"

static const char *TAG = "dose_tracker";

static dose_state_t s_state;   /* 内存中的权威剂量状态 */
static bool s_loaded = false;

bool dose_tracker_load(void)
{
    if (flash_store_load(&s_state)) {
        s_loaded = true;
        ESP_LOGI(TAG, "restored: seq=%lu delivered_ul=%lu", (unsigned long)s_state.seq,
                 (unsigned long)s_state.delivered_ul);
        return true;
    }
    /* 双槽损坏：返回失败，调用方进入 LOCKOUT，绝不自动清零 */
    ESP_LOGE(TAG, "dose state corrupt, refusing to reset");
    return false;
}

void dose_tracker_add_ul(uint32_t ul)
{
    if (!s_loaded) {
        /* 防御：未加载成功前禁止任何输注计数修改 */
        return;
    }
    s_state.delivered_ul += ul;
    s_state.seq++;
    s_state.last_ts = (uint32_t)(esp_timer_get_time() / 1000000ULL);
}

uint32_t dose_tracker_get_ul(void)
{
    return s_state.delivered_ul;
}

uint32_t dose_tracker_get_u_centi(void)
{
    /* µL → 厘单位：1µL = 10 厘单位（因为 1U=10µL=100 厘单位） */
    return s_state.delivered_ul * 10u;
}

bool dose_tracker_sync(void)
{
    if (!s_loaded) {
        return false;
    }
    return flash_store_save(&s_state);
}
