#ifndef LED_TASK_H
#define LED_TASK_H

#include "led_strip.h"

/**
 * @brief 初始化 WS2812 LED 并创建 LED 控制任务
 */
void led_task_init(void);
void led_blink_task_ctl(bool on_off);
bool led_blink_task_get_state(void);
#endif // LED_TASK_H