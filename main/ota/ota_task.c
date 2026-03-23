#include "ota_task.h"
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_https_ota.h"
#include "esp_tls.h" // tls认证
#include "esp_ota_ops.h"   // fun esp_ota_get_running_partition
#include "esp_app_desc.h"  // fun esp_app_desc_t

// ===================== HTTPS 服务器 固件地址 =====================
#define OTA_FIRMWARE_URL "https://test.eehaiou.com/prj-v1_0_1.bin"
char g_ota_url[256] = {0};

static const char *TAG = "OTA_TASK";
static EventGroupHandle_t s_ota_event_group;       // OTA触发事件组

// OTA触发开始标志位
#define OTA_EVENT_OTA_START BIT0


//OTA 升级核心任务 
static void ota_task_entry(void *pvParameter) {
    // 等待触发信号
    ESP_LOGI(TAG, "OTA任务等待触发... ");
    xEventGroupWaitBits(s_ota_event_group, OTA_EVENT_OTA_START, pdTRUE, pdFALSE, portMAX_DELAY);

    // 检查 URL 是否有效
    if (strlen(g_ota_url) == 0) {
        ESP_LOGE(TAG, "无效的 OTA URL");
        vTaskDelete(NULL);
        return;
    }

    // 开始执行OTA升级
    ESP_LOGI(TAG, "收到触发信号,开始HTTPS OTA升级: %s", g_ota_url);

    // HTTPS OTA 配置, 跳过证书验证
    esp_http_client_config_t http_cfg = {        
        .url = g_ota_url,                              // 阿里云下发的动态 URL
        .timeout_ms = 120000,
        .keep_alive_enable = true,
        .skip_cert_common_name_check = true,         // 关键：显式跳过证书域名校验
        .cert_pem = NULL,                            // 不使用证书
        .use_global_ca_store = false,                // 不使用全局 CA 存储

    };

    esp_https_ota_config_t ota_config = {
        .http_config = &http_cfg,
        .partial_http_download = true,  // 启用分块下载
        .max_http_request_size = 8192,  // 每块大小（字节）        
    };

    // 执行OTA升级
    esp_err_t ret = esp_https_ota(&ota_config);
    if (ret == ESP_OK) {
        ESP_LOGI(TAG, "OTA upgrade has been successful! The system is about to restart.");
        esp_restart();
    } else {
        ESP_LOGE(TAG, "OTA upgrade failed: %s", esp_err_to_name(ret));
    }

    vTaskDelete(NULL);
}



// 触发OTA升级开始
void ota_trigger_upgrade_start(void) {
    if (s_ota_event_group != NULL) {
        xEventGroupSetBits(s_ota_event_group, OTA_EVENT_OTA_START);
        ESP_LOGI(TAG, "OTA upgrade_start triggered");
    }
}

void ota_task_init(void) {
    //测试读取固件头部版本号   
    ESP_LOGE(TAG, "get_app_version:%s", get_app_version());

    //esp_tls_init_global_ca_store();   // 初始化全局 CA 存储,生产环境启用正式证书
    //ESP_LOGI(TAG, "init_global_ca ok");

    // 创建OTA事件组
    s_ota_event_group = xEventGroupCreate();

    // 创建OTA任务
    xTaskCreate(ota_task_entry, "ota_task", 1024 * 8, NULL, 5, NULL);
    ESP_LOGI(TAG, "ota_task_entry Create ok");
}



const char* get_app_version(void)
{
    static char app_version[32] = {0};
    if (app_version[0] == 0) {
        const esp_partition_t *running = esp_ota_get_running_partition();
        if (running == NULL) {
            return "unknown";
        }
        esp_app_desc_t app_desc;
        esp_err_t err = esp_ota_get_partition_description(running, &app_desc);
        if (err != ESP_OK) {
            return "unknown";
        }
        snprintf(app_version, sizeof(app_version), "%s", app_desc.version);
    }
    return app_version;
}

