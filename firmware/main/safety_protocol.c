/*
 * safety_protocol.c — 与安全 MCU 的 UART 握手实现
 *
 * 骨架说明：采用阻塞式收发 + 超时（简单可靠，便于先跑通）。
 * 生产化改进方向：ISR 收帧 + 状态机解析；心跳与剂量请求去耦。
 */
#include "safety_protocol.h"

#include <string.h>

#include "driver/uart.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "safety_protocol";

/* UART 配置：UART1（UART0 留给日志控制台） */
#define SAFETY_UART_NUM    UART_NUM_1
#define SAFETY_UART_TX     GPIO_NUM_17
#define SAFETY_UART_RX     GPIO_NUM_18
#define SAFETY_UART_BAUD   115200

#define FRAME_LEN   8
#define F_SYNC0     0xAA
#define F_SYNC1     0x55

#define CMD_DOSE_REQ     0x01
#define CMD_HEARTBEAT    0x02
#define CMD_DOSE_DONE    0x03
#define CMD_STATUS_QUERY 0x04

#define RESP_OK          0x81
#define RESP_DENY        0x82
#define RESP_STATUS      0x80

#define RX_TIMEOUT_MS    100
#define HEARTBEAT_PERIOD_MS 500

/* ---- CRC8（多项式 0x07，初值 0） ---- */
static uint8_t crc8(const uint8_t *data, size_t len)
{
    uint8_t crc = 0;
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int b = 0; b < 8; b++) {
            crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x07) : (uint8_t)(crc << 1);
        }
    }
    return crc;
}

static void build_frame(uint8_t *f, uint8_t cmd, uint16_t p1, uint16_t p2)
{
    f[0] = F_SYNC0;
    f[1] = F_SYNC1;
    f[2] = cmd;
    f[3] = (uint8_t)(p1 >> 8);
    f[4] = (uint8_t)(p1 & 0xFF);
    f[5] = (uint8_t)(p2 >> 8);
    f[6] = crc8(f, 6);
    f[7] = 0x0D;
}

/* 发送一帧并等待应答。reply 至少 4 字节。返回 true=收到合法应答（SYNC 校验+CRC 校验） */
static bool tx_rx(const uint8_t *frame, uint8_t *reply, size_t reply_len)
{
    int written = uart_write_bytes(SAFETY_UART_NUM, frame, FRAME_LEN);
    if (written != FRAME_LEN) {
        return false;
    }
    uint8_t buf[16] = {0};
    size_t got = 0;
    int64_t deadline = esp_timer_get_time() + RX_TIMEOUT_MS * 1000;
    while (got < reply_len && esp_timer_get_time() < deadline) {
        int n = uart_read_bytes(SAFETY_UART_NUM, buf + got, reply_len - got,
                                pdMS_TO_TICKS(10));
        if (n > 0) {
            got += (size_t)n;
        }
    }
    if (got < reply_len) {
        return false;
    }
    if (buf[0] != F_SYNC0 || buf[1] != F_SYNC1) {
        return false;
    }
    if (crc8(buf, 6) != buf[6]) {
        return false;
    }
    memcpy(reply, buf, reply_len);
    return true;
}

static uint32_t s_heartbeat_counter = 0;

bool safety_init(void)
{
    uart_config_t cfg = {
        .baud_rate = SAFETY_UART_BAUD,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    esp_err_t err = uart_driver_install(SAFETY_UART_NUM, 256, 256, 0, NULL, 0);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "uart_driver_install: %s", esp_err_to_name(err));
        return false;
    }
    uart_param_config(SAFETY_UART_NUM, &cfg);
    uart_set_pin(SAFETY_UART_NUM, SAFETY_UART_TX, SAFETY_UART_RX, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    ESP_LOGI(TAG, "UART1 ready (%d baud)", SAFETY_UART_BAUD);
    return true;
}

bool safety_heartbeat(void)
{
    uint8_t frame[FRAME_LEN];
    build_frame(frame, CMD_HEARTBEAT, (uint16_t)(s_heartbeat_counter++ & 0xFFFF), 0);
    uint8_t reply[4];
    return tx_rx(frame, reply, sizeof(reply));
}

bool safety_request_dose(uint16_t dose_cu, bool *granted)
{
    uint8_t frame[FRAME_LEN];
    build_frame(frame, CMD_DOSE_REQ, dose_cu, 0);
    uint8_t reply[4];
    if (!tx_rx(frame, reply, sizeof(reply))) {
        *granted = false;
        return false; /* 通信失败：禁止输注 */
    }
    if (reply[2] == RESP_OK) {
        *granted = true;
        return true;
    }
    /* RESP_DENY：安全 MCU 已锁存断电 */
    *granted = false;
    return true;
}

void safety_dose_complete(uint16_t steps)
{
    uint8_t frame[FRAME_LEN];
    build_frame(frame, CMD_DOSE_DONE, steps, 0);
    uart_write_bytes(SAFETY_UART_NUM, frame, FRAME_LEN); /* fire-and-forget，审计用途 */
}

bool safety_query_status(uint8_t *status)
{
    uint8_t frame[FRAME_LEN];
    build_frame(frame, CMD_STATUS_QUERY, 0, 0);
    uint8_t reply[4];
    if (!tx_rx(frame, reply, sizeof(reply))) {
        return false;
    }
    if (reply[2] != RESP_STATUS) {
        return false;
    }
    *status = reply[3];
    return true;
}
