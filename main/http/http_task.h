#ifndef HTTP_TASK_H
#define HTTP_TASK_H

#include "freertos/event_groups.h"

// 互联网连通性事件组和位
extern EventGroupHandle_t internet_event_group;
#define INTERNET_CONNECTED_BIT BIT0

/**
 * @brief 初始化 HTTP 连通性检测任务
 */
void http_task_init(void);

#endif // HTTP_TASK_H