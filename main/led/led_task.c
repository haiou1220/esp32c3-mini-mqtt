#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "led_strip.h"
#include "esp_log.h"
#include "led_task.h"

TaskHandle_t  led_blink_TaskHandle = NULL;
static const char *TAG = "led_task";
static led_strip_handle_t led_strip;

#define BLINK_GPIO      8
#define BLINK_PERIOD_MS 1000

static bool led_state = false;
static bool led_switch = false;

/**
 * @brief LED 闪烁任务
 */
static void led_blink_task(void *pvParameters)
{
    while (1) {
        if (led_state) {
            led_strip_set_pixel(led_strip, 0, 16, 16, 16); // 亮白色
            led_strip_refresh(led_strip);
        } else {
            led_strip_clear(led_strip);
        }
        led_state = !led_state;
        led_switch = true;
        vTaskDelay(pdMS_TO_TICKS(BLINK_PERIOD_MS));
    }
}

void led_task_init(void)
{
    ESP_LOGI(TAG, "Initializing WS2812 on GPIO %d", BLINK_GPIO);

    led_strip_config_t strip_config = {
        .strip_gpio_num = BLINK_GPIO,
        .max_leds = 1,
        .color_component_format = LED_STRIP_COLOR_COMPONENT_FMT_GRB,
    };

    led_strip_rmt_config_t rmt_config = {
        .resolution_hz = 10 * 1000 * 1000,
        .flags.with_dma = false,
    };

    ESP_ERROR_CHECK(led_strip_new_rmt_device(&strip_config, &rmt_config, &led_strip));
    led_strip_clear(led_strip);  // 初始灭

    // 创建 LED 任务
    xTaskCreate(led_blink_task, "led_blink", 2048, NULL, 5, &led_blink_TaskHandle);
}


/**
 * @brief LED 闪烁任务 控制
 */
void led_blink_task_ctl(bool on_off)
{
    if(on_off)
    {
        led_switch = 1;
        ESP_LOGI(TAG, "led_blink_task_ctl: %d", on_off);
        if(NULL != led_blink_TaskHandle)
            vTaskResume(led_blink_TaskHandle);    
    }else{
        led_strip_clear(led_strip);
        led_switch = 0;
        ESP_LOGI(TAG, "led_blink_task_ctl: %d", on_off);
        if(NULL != led_blink_TaskHandle)
            vTaskSuspend(led_blink_TaskHandle);
    }
}

/**
 * @brief 返回状态
 * 
 * @return true 
 * @return false 
 */
bool led_blink_task_get_state(void)
{
    return led_switch;
}
