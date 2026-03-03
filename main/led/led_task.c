#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "led_strip.h"
#include "esp_log.h"
#include "led_task.h"

static const char *TAG = "led_task";
static led_strip_handle_t led_strip;

#define BLINK_GPIO      8
#define BLINK_PERIOD_MS 1000

/**
 * @brief LED 闪烁任务
 */
static void led_blink_task(void *pvParameters)
{
    bool led_state = false;
    while (1) {
        if (led_state) {
            led_strip_set_pixel(led_strip, 0, 16, 16, 16); // 亮白色
            led_strip_refresh(led_strip);
        } else {
            led_strip_clear(led_strip);
        }
        led_state = !led_state;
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
    xTaskCreate(led_blink_task, "led_blink", 2048, NULL, 5, NULL);
}