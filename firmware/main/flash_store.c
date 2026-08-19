/*
 * flash_store.c — Flash 双槽持久化实现（NVS 双键 + CRC32）
 */
#include "flash_store.h"

#include <string.h>

#include "esp_log.h"
#include "nvs.h"
#include "nvs_flash.h"

static const char *TAG = "flash_store";

#define NVS_NAMESPACE "pump"
#define NVS_KEY_A     "dose_a"
#define NVS_KEY_B     "dose_b"

/* ---- 自包含 CRC32（多项式 0xEDB88320） ---- */
uint32_t flash_store_crc32(const void *data, size_t len)
{
    const uint8_t *p = (const uint8_t *)data;
    uint32_t crc = 0xFFFFFFFFu;
    while (len--) {
        crc ^= *p++;
        for (int i = 0; i < 8; i++) {
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
        }
    }
    return crc ^ 0xFFFFFFFFu;
}

static uint32_t state_crc(const dose_state_t *s)
{
    /* 只对前 3 个字段算 CRC（crc 字段本身除外） */
    return flash_store_crc32(s, offsetof(dose_state_t, crc));
}

static bool state_valid(const dose_state_t *s)
{
    return s->crc == state_crc(s);
}

static void state_finalize(dose_state_t *s)
{
    s->crc = state_crc(s);
}

/* ---- 单槽读写 ---- */
static bool slot_load(nvs_handle_t h, const char *key, dose_state_t *out)
{
    size_t len = sizeof(*out);
    esp_err_t err = nvs_get_blob(h, key, out, &len);
    if (err != ESP_OK || len != sizeof(*out)) {
        return false;
    }
    return state_valid(out);
}

static bool slot_save(nvs_handle_t h, const char *key, const dose_state_t *s)
{
    esp_err_t err = nvs_set_blob(h, key, s, sizeof(*s));
    if (err != ESP_OK) {
        return false;
    }
    return nvs_commit(h) == ESP_OK;
}

/* ---- 对外接口 ---- */

static nvs_handle_t s_nvs = 0;
static bool s_ready = false;

bool flash_store_init(void)
{
    /* 首次启动时 NVS 可能未初始化（例如新分区），此处调用是幂等的 */
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_flash_init failed: %s", esp_err_to_name(err));
        return false;
    }
    err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &s_nvs);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_open failed: %s", esp_err_to_name(err));
        return false;
    }
    s_ready = true;
    return true;
}

bool flash_store_load(dose_state_t *out)
{
    if (!s_ready) {
        return false;
    }

    dose_state_t a, b;
    bool ok_a = slot_load(s_nvs, NVS_KEY_A, &a);
    bool ok_b = slot_load(s_nvs, NVS_KEY_B, &b);

    if (!ok_a && !ok_b) {
        /* 双槽全坏：绝不猜测，调用方进入 LOCKOUT */
        ESP_LOGE(TAG, "both slots corrupt, refusing to guess");
        return false;
    }
    if (ok_a && ok_b) {
        /* 两槽都有效：取 seq 大者 */
        *out = (a.seq >= b.seq) ? a : b;
        return true;
    }
    /* 单槽有效：恢复它并重建另一槽（提高冗余） */
    *out = ok_a ? a : b;
    if (!slot_save(s_nvs, ok_a ? NVS_KEY_B : NVS_KEY_A, out)) {
        ESP_LOGW(TAG, "failed to rebuild redundant slot");
    }
    return true;
}

bool flash_store_save(const dose_state_t *state)
{
    if (!s_ready) {
        return false;
    }
    /* 读两槽，写"旧"的一侧（seq 较小者），保持双槽交替 */
    dose_state_t a, b;
    bool ok_a = slot_load(s_nvs, NVS_KEY_A, &a);
    bool ok_b = slot_load(s_nvs, NVS_KEY_B, &b);

    dose_state_t copy = *state;
    state_finalize(&copy);

    bool use_a;
    if (!ok_a && !ok_b) {
        use_a = true;
    } else if (!ok_a) {
        use_a = true;
    } else if (!ok_b) {
        use_a = false;
    } else {
        use_a = (a.seq <= b.seq); /* 写较旧的一侧 */
    }
    return slot_save(s_nvs, use_a ? NVS_KEY_A : NVS_KEY_B, &copy);
}
