#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_log.h"
#include "esp_http_client.h"
#include "http_task.h"
#include "wifi_task.h"   // 需要等待 WIFI_CONNECTED_BIT

static const char *TAG = "http_task";
EventGroupHandle_t internet_event_group = NULL;

// 测试 URL（建议用 baidu）
#define TEST_URL "http://www.baidu.com"

/**
 * @brief 执行一次 HTTP 请求，返回是否成功
 */
static bool test_internet_connection(void)
{
    esp_http_client_config_t config = {
        .url = TEST_URL,
        .timeout_ms = 5000,
        .method = HTTP_METHOD_HEAD,   // 只获取头，节省流量
    };
    esp_http_client_handle_t client = esp_http_client_init(&config);
    esp_err_t err = esp_http_client_perform(client);
    esp_http_client_cleanup(client);

    if (err == ESP_OK) {
        ESP_LOGI(TAG, "Internet connection OK");
        return true;
    } else {
        ESP_LOGW(TAG, "Internet connection FAILED (err=%d)", err);
        return false;
    }
}

/**
 * @brief HTTP 连通性检测任务
 */
static void http_monitor_task(void *pvParameters)
{
    // 1. 等待 Wi-Fi 连接成功
    xEventGroupWaitBits(wifi_event_group, WIFI_CONNECTED_BIT,
                        false, true, portMAX_DELAY);
    ESP_LOGI(TAG, "Wi-Fi connected, start internet monitoring");

    // 2. 循环检测，直到成功一次
    bool connected = false;
    while (!connected) {
        connected = test_internet_connection();
        if (!connected) {
            vTaskDelay(pdMS_TO_TICKS(5000)); // 失败后等待 5 秒再试
        }
    }

    // 3. 设置事件组，通知 MQTT 任务可以启动
    xEventGroupSetBits(internet_event_group, INTERNET_CONNECTED_BIT);
    ESP_LOGI(TAG, "Internet reachable, MQTT can start now");

    // 4. 可选：删除本任务，或让其进入永久阻塞（这里选择删除）
    vTaskDelete(NULL);
}

void http_task_init(void)
{
    // 创建互联网事件组
    if (internet_event_group == NULL) {
        internet_event_group = xEventGroupCreate();
    }

    // 创建检测任务
    xTaskCreate(http_monitor_task, "http_monitor", 4096, NULL, 3, NULL);
}