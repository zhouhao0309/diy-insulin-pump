/*
 * flash_store.h — Flash 双槽持久化（SR-04 核心）
 *
 * 设计（DESIGN.md SR-04）：
 *   - 剂量状态以"双槽交替写入 + CRC32 校验"保存
 *   - 每次写入递增序列号 seq
 *   - 读取时：两个槽都校验 CRC，取 seq 较大者；两槽不一致且 CRC 均通过时，取 seq 较大者并重写另一槽
 *   - 任何槽 CRC 失败且无法恢复 → 返回错误，调用方必须进入 LOCKOUT（绝不猜测）
 *
 * 骨架版本使用 NVS 实现双键（dose_a / dose_b），NVS 保证单次写入原子性并做磨损均衡；
 * 升级路径：改用独立 storage 分区 + 原始 flash 读写，协议不变。
 */
#ifndef FLASH_STORE_H
#define FLASH_STORE_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 剂量状态记录（µL 为单位，1U = 10µL，避免浮点） */
typedef struct {
    uint32_t seq;            /* 单调递增序列号，用于选槽 */
    uint32_t delivered_ul;   /* 累计已输注量，µL */
    uint32_t last_ts;        /* 最后输注时间戳（秒） */
    uint32_t crc;            /* 前三个字段的 CRC32，置尾 */
} dose_state_t;

/* 初始化持久化（NVS 打开）；失败返回 false */
bool flash_store_init(void);

/* 加载剂量状态。
 * 成功：*out 填充恢复的状态，返回 true。
 * 失败（双槽均损坏）：返回 false，调用方必须进入 LOCKOUT。 */
bool flash_store_load(dose_state_t *out);

/* 保存剂量状态（写 seq 较小/较旧的槽并交替）。失败返回 false。 */
bool flash_store_save(const dose_state_t *state);

/* 自包含 CRC32（多项式 0xEDB88320，无表实现，可在主机上单元测试） */
uint32_t flash_store_crc32(const void *data, size_t len);

#ifdef __cplusplus
}
#endif

#endif /* FLASH_STORE_H */
