/*
 * dose_tracker.h — 剂量追踪（SR-04/05 核心）
 *
 * 原则：
 *   - 输注量一律以 µL 整数累计（1U = 10µL），杜绝浮点漂移
 *   - 每次电机"确认步进"后调用 dose_tracker_add_ul() 立即更新内存计数
 *   - 周期调用 dose_tracker_sync() 持久化到 flash_store
 *   - 启动时 dose_tracker_load()：成功则恢复计数；失败 → 调用方必须 LOCKOUT
 */
#ifndef DOSE_TRACKER_H
#define DOSE_TRACKER_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define UL_PER_U 10u   /* 1U = 10µL */

/* 启动加载。返回 true=恢复成功（含首次初始化为 0），false=数据损坏需 LOCKOUT */
bool dose_tracker_load(void);

/* 累计一次已确认的输注量（µL）。调用方必须在电机步进被编码器确认后调用。 */
void dose_tracker_add_ul(uint32_t ul);

/* 累计已输注量（µL / U） */
uint32_t dose_tracker_get_ul(void);
uint32_t dose_tracker_get_u_centi(void);   /* 单位：厘单位，1U=100 厘单位，便于整数运算 */

/* 立即持久化（掉电保护点：每次输注结束、以及周期心跳） */
bool dose_tracker_sync(void);

#ifdef __cplusplus
}
#endif

#endif /* DOSE_TRACKER_H */
