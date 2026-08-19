/*
 * attiny85_safety.ino — 安全 MCU 固件（ATtiny85 / Digispark）
 *
 * 角色（DESIGN.md 6.4 + SR-01/02/03/08）：
 *   - 独立校验每一次剂量请求（单次上限 + 速率上限），超限 → 拒绝并【锁存断电】
 *   - 独占控制电机电源 MOSFET（栅极只接本 MCU，主控无法绕过）
 *   - 看门狗：主控心跳缺失 → 断电
 *
 * 要求：无动态内存、无中断内长运算、状态转移显式、≤300 行、单独评审。
 *
 * 硬件连接（Digispark）：
 *   P2 = UART RX（接主控 TX）
 *   P1 = UART TX（接主控 RX，可选，用于回状态；注意 P3/P4 是 USB 引脚，不能用作串口）
 *   P0 = MOSFET 栅极（电机电源，低=闭合/供电；按实际电路调整极性）
 *   复位后需重新配对才能重新供电（锁存语义：拔电重插 = 物理复位）
 *
 * 烧录：Arduino IDE 选 "Digispark (Default 16.5MHz)"，ATtiny85 用 ArduinoISP 或 Digispark 引导。
 */

#include <SoftwareSerial.h>
#include <avr/wdt.h>

/* ---- 引脚（P3/P4 为 USB 引脚，禁止用于串口） ---- */
#define PIN_UART_RX  2
#define PIN_UART_TX  1
#define PIN_MOSFET   0

/* ---- 安全上限（硬编码，仅改固件才能改） ---- */
#define MAX_SINGLE_DOSE_CU   500   /* 单次 ≤ 5U（厘单位） */
#define MAX_HOURLY_DOSE_CU   1000  /* 连续 1h ≤ 10U */
#define WATCHDOG_TIMEOUT_MS  1000  /* 主控心跳超时 */

/* ---- 帧协议（与主控一致） ---- */
#define FRAME_LEN 8
#define F_SYNC0 0xAA
#define F_SYNC1 0x55
#define CMD_DOSE_REQ  0x01
#define CMD_HEARTBEAT 0x02
#define CMD_DOSE_DONE 0x03
#define CMD_STATUS    0x04
#define RESP_OK       0x81
#define RESP_DENY     0x82
#define RESP_STATUS   0x80

SoftwareSerial uart(PIN_UART_RX, PIN_UART_TX);

static bool power_latched_off = false;
static bool power_on = false;
static unsigned long last_heartbeat_ms = 0;

/* ---- 每小时剂量积分（滚动窗口，简化实现：64 桶 × 56s ≈ 1h） ---- */
#define RATE_BUCKETS 64
static unsigned int rate_buckets[RATE_BUCKETS];
static unsigned long last_bucket_flip_ms = 0;
static unsigned long rate_total_cu = 0;

static uint8_t crc8(const uint8_t *d, size_t n)
{
    uint8_t crc = 0;
    for (size_t i = 0; i < n; i++) {
        crc ^= d[i];
        for (int b = 0; b < 8; b++) {
            crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x07) : (uint8_t)(crc << 1);
        }
    }
    return crc;
}

static void reply(uint8_t cmd, uint8_t p)
{
    uint8_t f[FRAME_LEN] = { F_SYNC0, F_SYNC1, cmd, p, 0, 0, 0, 0x0D };
    f[6] = crc8(f, 6);
    uart.write(f, FRAME_LEN);
}

/* 滚动窗口更新：按 56 秒粒度翻转桶 */
static void rate_tick(void)
{
    unsigned long now = millis();
    unsigned long elapsed = now - last_bucket_flip_ms;
    unsigned long buckets_to_flip = elapsed / 56000UL;
    if (buckets_to_flip > RATE_BUCKETS) buckets_to_flip = RATE_BUCKETS;
    for (unsigned long i = 0; i < buckets_to_flip; i++) {
        unsigned int idx = (last_bucket_flip_ms / 56000UL) % RATE_BUCKETS;
        rate_total_cu -= rate_buckets[idx];
        rate_buckets[idx] = 0;
        last_bucket_flip_ms += 56000UL;
    }
    if (elapsed >= 56000UL) last_bucket_flip_ms = now;
}

static bool rate_add(uint16_t cu)
{
    rate_tick();
    unsigned int idx = (millis() / 56000UL) % RATE_BUCKETS;
    if (rate_total_cu + cu > MAX_HOURLY_DOSE_CU) return false;
    rate_buckets[idx] += cu;
    rate_total_cu += cu;
    return true;
}

static void handle_frame(const uint8_t f[FRAME_LEN])
{
    if (f[0] != F_SYNC0 || f[1] != F_SYNC1) return;
    if (crc8(f, 6) != f[6]) return;

    switch (f[2]) {
    case CMD_DOSE_REQ: {
        uint16_t cu = ((uint16_t)f[3] << 8) | f[4];
        if (power_latched_off || cu == 0 || cu > MAX_SINGLE_DOSE_CU || !rate_add(cu)) {
            /* 拒绝：锁存断电（任何一次拒绝都永久锁定，需物理复位） */
            power_latched_off = true;
            power_on = false;
            digitalWrite(PIN_MOSFET, HIGH); /* 断开电机电源（极性按电路调整） */
            reply(RESP_DENY, 0x01);
        } else {
            power_on = true;
            digitalWrite(PIN_MOSFET, LOW);  /* 闭合电机电源 */
            reply(RESP_OK, 0x00);
        }
        break;
    }
    case CMD_HEARTBEAT:
        last_heartbeat_ms = millis();
        break;
    case CMD_DOSE_DONE:
        /* 审计计数（简化：无存储，仅复位电源） */
        power_on = false;
        digitalWrite(PIN_MOSFET, HIGH);
        break;
    case CMD_STATUS: {
        uint8_t st = 0;
        if (power_on) st |= 0x01;
        if (power_latched_off) st |= 0x02;
        reply(RESP_STATUS, st);
        break;
    }
    default:
        reply(0x8F, f[2]); /* 未知命令 */
        break;
    }
}

void setup()
{
    pinMode(PIN_MOSFET, OUTPUT);
    digitalWrite(PIN_MOSFET, HIGH); /* 上电默认断开电源（fail-safe） */

    uart.begin(115200);
    memset(rate_buckets, 0, sizeof(rate_buckets));
    last_heartbeat_ms = millis();

    wdt_enable(WDTO_1S); /* 硬件看门狗兜底：1s 内主循环被卡死也会复位 */
}

void loop()
{
    /* 主控心跳超时 → 断开电源（即使未被锁存） */
    if (power_on && (millis() - last_heartbeat_ms > WATCHDOG_TIMEOUT_MS)) {
        power_on = false;
        digitalWrite(PIN_MOSFET, HIGH);
        power_latched_off = true; /* 心跳丢失视为安全事件，锁存 */
    }

    while (uart.available() >= FRAME_LEN) {
        uint8_t f[FRAME_LEN];
        if (uart.peek() != F_SYNC0) {
            uart.read(); /* 丢一个字节，重新对齐 */
            continue;
        }
        for (int i = 0; i < FRAME_LEN; i++) f[i] = (uint8_t)uart.read();
        handle_frame(f);
    }

    wdt_reset(); /* 喂硬件看门狗（只要 loop 活着就不会复位；复位=断电安全态） */
    delay(5);
}
