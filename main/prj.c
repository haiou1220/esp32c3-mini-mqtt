#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "led_strip.h"
#include "esp_log.h"

static const char *TAG = "WS2812";
// 请根据你的硬件修改为正确的GPIO引脚号
#define BLINK_GPIO 8

static led_strip_handle_t led_strip;

static void configure_led(void)
{
    ESP_LOGI(TAG, "Initializing WS2812 on GPIO %d", BLINK_GPIO);

    // 1. LED灯带通用配置
    led_strip_config_t strip_config = {
        .strip_gpio_num = BLINK_GPIO,      // 连接的GPIO
        .max_leds = 1,                      // 灯珠数量，这里只有1个
        .color_component_format = LED_STRIP_COLOR_COMPONENT_FMT_GRB, // 颜色格式 (一般是GRB)
    };

    // 2. 选择RMT作为后端驱动 (ESP32-C3最合适)
    led_strip_rmt_config_t rmt_config = {
        .resolution_hz = 10 * 1000 * 1000, // 10MHz 分辨率
        .flags.with_dma = false,            // 驱动少量LED不需要DMA
    };

    // 3. 创建LED灯带句柄
    ESP_ERROR_CHECK(led_strip_new_rmt_device(&strip_config, &rmt_config, &led_strip));

    // 4. 初始状态下清空灯带（所有灯熄灭）
    led_strip_clear(led_strip);
}

void app_main(void)
{
    configure_led();

    while (1) {
        ESP_LOGI(TAG, "Setting LED to RED!");
        // 设置第0个灯珠为红色 (R=255, G=0, B=0)
        led_strip_set_pixel(led_strip, 0, 255, 0, 0);
        // 刷新数据，使颜色生效
        led_strip_refresh(led_strip);
        vTaskDelay(pdMS_TO_TICKS(1000));

        ESP_LOGI(TAG, "Clearing LED...");
        led_strip_clear(led_strip);
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}