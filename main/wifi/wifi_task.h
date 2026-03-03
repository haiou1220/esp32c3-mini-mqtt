#ifndef WIFI_TASK_H
#define WIFI_TASK_H

#include "freertos/event_groups.h"

// 事件组句柄，外部可通过它等待 Wi-Fi 连接成功
extern EventGroupHandle_t wifi_event_group;
#define WIFI_CONNECTED_BIT BIT0

/**
 * @brief 初始化 Wi-Fi 并启动连接（STA 模式）
 */
void wifi_task_init(void);

#endif // WIFI_TASK_H