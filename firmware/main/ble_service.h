/*
 * ble_service.h — BLE GATT 服务（骨架，NimBLE 外设）
 *
 * 服务/特征（DESIGN.md 第 7 章）：
 *   Service  A000...
 *     Status        Notify   泵状态 JSON
 *     DoseCommand   Write    输注命令（cJSON）
 *     DoseAck       Indicate 执行结果
 *     Config        Read/Write 上限/速率等配置
 *     Alarm         Notify   报警
 *     History       Read     最近剂量事件（分页）
 *
 * 骨架实现：NimBLE 初始化 + GATT 服务注册 + 占位回调。
 */
#ifndef BLE_SERVICE_H
#define BLE_SERVICE_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

bool ble_service_init(void);

/* 由 alarm.c 调用：广播报警（线程安全地排队到 NimBLE 上下文） */
void ble_service_notify_alarm(uint32_t code);

#ifdef __cplusplus
}
#endif

#endif /* BLE_SERVICE_H */
