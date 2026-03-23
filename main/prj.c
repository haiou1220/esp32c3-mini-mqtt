#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "led/led_task.h"
#include "wifi/wifi_task.h"
#include "http/http_task.h"
#include "mqtt/mqtt_task.h"
#include "modbus/modbus_task.h"
#include "ota/ota_task.h"

static const char *TAG = "main";

void app_main(void)
{
    ESP_LOGI(TAG, "System starting...");

    // 初始化 LED 任务
    led_task_init();

    // 初始化 Wi-Fi 任务
    wifi_task_init();

    // 等待 Wi-Fi 连接成功后再启动其他任务
    xEventGroupWaitBits(wifi_event_group, WIFI_CONNECTED_BIT, false, true, portMAX_DELAY);

    // 初始化 HTTP 连通性检测任务（会等待 Wi-Fi 连接）
    http_task_init();

    // 初始化 MQTT 任务（会等待互联网连通）
    mqtt_task_init();

    // 初始化 Modbus 任务
    // modbus_task_init(); //测试ota,暂时禁用

    // 初始化 OTA 任务
    ota_task_init();

    while (1)
    {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }    
}