/*
 * ble_service.c — BLE GATT 骨架（NimBLE）
 *
 * 注意：NimBLE API 随 ESP-IDF 版本略有差异，本文件是"结构参考"，
 * 首次编译请按所用 IDF 版本核对 nimble_* 调用（最可能需迭代的文件）。
 */
#include "ble_service.h"

#include <string.h>

#include "esp_log.h"
#include "nvs_flash.h"

#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "host/ble_hs.h"
#include "host/util/util.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"

static const char *TAG = "ble_service";

/* 服务 UUID（DESIGN.md 7.1，示例 A000 前缀） */
static const ble_uuid128_t s_svc_uuid =
    BLE_UUID128_INIT(0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xA0);

static int gatt_event_handler(struct ble_gatt_event *event, void *arg);

/* 特征定义（占位长度与回调；载荷格式后续用 cJSON 实现） */
static int chr_status_access(uint16_t conn_handle, uint16_t attr_handle,
                             struct ble_gatt_access_ctxt *ctxt, void *arg);
static int chr_dose_access(uint16_t conn_handle, uint16_t attr_handle,
                           struct ble_gatt_access_ctxt *ctxt, void *arg);

static const struct ble_gatt_svc_def gatt_svcs[] = {
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = &s_svc_uuid.u,
        .characteristics = (struct ble_gatt_chr_def[]){
            {
                .uuid = BLE_UUID128_DECLARE(0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                                            0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xA1),
                .access_cb = chr_status_access,
                .flags = BLE_GATT_CHR_F_NOTIFY,
            },
            {
                .uuid = BLE_UUID128_DECLARE(0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                                            0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xA2),
                .access_cb = chr_dose_access,
                .flags = BLE_GATT_CHR_F_WRITE,
            },
            { 0 }, /* 终止 */
        },
    },
};

static void advertise(void)
{
    struct ble_gap_adv_params adv_params;
    struct ble_hs_adv_fields fields;
    memset(&fields, 0, sizeof(fields));
    memset(&adv_params, 0, sizeof(adv_params));

    fields.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
    ble_gap_adv_set_fields(&fields);

    adv_params.conn_mode = BLE_GAP_CONN_MODE_UND;
    adv_params.disc_mode = BLE_GAP_DISC_MODE_GEN;
    ble_gap_adv_start(BLE_OWN_ADDR_PUBLIC, NULL, BLE_HS_FOREVER, &adv_params,
                      gatt_event_handler, NULL);
}

static int gatt_event_handler(struct ble_gatt_event *event, void *arg)
{
    switch (event->type) {
    case BLE_GAP_EVENT_CONNECT:
        if (event->connect.status == 0) {
            ESP_LOGI(TAG, "connected");
        } else {
            advertise(); /* 断开后重开广播 */
        }
        break;
    default:
        break;
    }
    return 0;
}

static int chr_status_access(uint16_t conn_handle, uint16_t attr_handle,
                             struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    /* TODO: 组装状态 JSON（cJSON）并通过 ble_gatts_notify_custom 推送 */
    return BLE_ATT_ERR_UNLIKELY;
}

static int chr_dose_access(uint16_t conn_handle, uint16_t attr_handle,
                           struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    if (ctxt->op == BLE_GATT_ACCESS_OP_WRITE_CHR) {
        /* TODO: 解析命令（cJSON）→ 校验 → 转 state_machine/安全握手 → 回 DoseAck */
        ESP_LOGI(TAG, "dose command received (%d bytes)", ctxt->om->om_len);
    }
    return 0;
}

static void host_task(void *param)
{
    nimble_port_run(); /* 阻塞，由 NimBLE 托管 */
}

bool ble_service_init(void)
{
    int rc = nimble_port_init();
    if (rc != ESP_OK) {
        ESP_LOGE(TAG, "nimble_port_init: %d", rc);
        return false;
    }

    ble_svc_gap_device_name_set("Pump-0001");
    ble_svc_gap_init();
    ble_svc_gatt_init();
    rc = ble_gatts_count_cfg(gatt_svcs);
    if (rc != 0) {
        ESP_LOGE(TAG, "ble_gatts_count_cfg: %d", rc);
        return false;
    }
    rc = ble_gatts_add_svcs(gatt_svcs);
    if (rc != 0) {
        ESP_LOGE(TAG, "ble_gatts_add_svcs: %d", rc);
        return false;
    }

    nimble_port_freertos_init(host_task);
    advertise();
    ESP_LOGI(TAG, "BLE advertising");
    return true;
}

void ble_service_notify_alarm(uint32_t code)
{
    /* TODO: 找到 conn_handle 后 ble_gatts_notify_custom 推送 Alarm 特征 */
    ESP_LOGW(TAG, "alarm notify code=0x%02x (stub)", (unsigned)code);
}
