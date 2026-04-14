#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_log.h"
#include "mqtt_task.h"
#include "mqtt_client.h"
#include "http_task.h"   // 需要等待 INTERNET_CONNECTED_BIT
#include "mqtt_aiot_sign.h" //签名
#include "led_task.h" //led控制
#include "cJSON.h" //cjson 使用
#include "modbus_task.h" //modbus使用

// 检查是否存在 mqtt_cre.h，该文件gitignore
#if __has_include("mqtt_cre.h")
    #include "mqtt_cre.h"
#else
    // 不存在时使用默认占位符
    // 阿里云设备三元组和区域信息定义
    #define MQTT_CRE_PRODUCT_KEY    "product_key"
    #define MQTT_CRE_DEVICE_NAME    "device_name"
    #define MQTT_CRE_DEVICE_SECRET  "device_secret"
    #define MQTT_CRE_REGION_ID      "cn-shanghai" // 实例区域
#endif

static const char *TAG = "mqtt_task";
//MQTT 事件回调函数，处理连接、断开、订阅、数据接收等事件
static void mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data);

static void mqtt_update_modbus_sensor_data(esp_mqtt_client_handle_t client, QueueHandle_t modbus_queue_handle);

static void process_json_custom_topic_get_command_input(esp_mqtt_client_handle_t client,
    const char *data, int len);
static void process_json_custom_topic_update_sensor_output(esp_mqtt_client_handle_t client, 
    float temp, float hum);
static void process_json_custom_topic_update_response_output(
    esp_mqtt_client_handle_t client, const char *action, const char *result);

static esp_mqtt_client_handle_t mqtt_client;
static bool mqtt_connected = false;  //用于跟踪 MQTT 连接状态的变量

/* 阿里云 mqtt */
#define USE_ALI_MQTT_PUBLISH_MODBUS_DATA_MSG_DEMO 0 // 是否启用发布 Modbus 数据到 MQTT 的示例代码
char ali_broker[128];
int ali_port = 1883; // 阿里云 MQTT 非加密端口，使用加密请改为 8883并配置证书

/* thingsboard mqtt */
#define TB_BROKER "192.168.2.30"
#define TB_PORT 11883 // Thingsboard MQTT 非加密端口，使用加密请改为 8883并配置证书
#define TB_CLIENT_ID "xnn7fo32lwpzgz56ks7h"
#define TB_USERNAME "sbu0bic9smatdufeh5st"
#define TB_PASSWORD "p8fg43v4f5rk545vaxxd"
#define TB_TOPIC_TELEMETRY "v1/devices/me/telemetry"

/**
 * @brief MQTT 工作任务
 */
static void mqtt_worker_task(void *pvParameters)
{
    // 等待互联网连通事件
    xEventGroupWaitBits(internet_event_group, INTERNET_CONNECTED_BIT,
                        false, true, portMAX_DELAY);
    ESP_LOGI(TAG, "Internet connected, starting MQTT...");

    // MQTT连接参数
    char clientId[150] = {0};
    char username[64] = {0};
    char password[65] = {0};

    // //阿里云签名算法生成 MQTT 连接参数
    // int ret = aiotMqttSign(MQTT_CRE_PRODUCT_KEY, 
    //                        MQTT_CRE_DEVICE_NAME, 
    //                        MQTT_CRE_DEVICE_SECRET,
    //                        clientId, username, password);
    // if (ret != 0) {
    //     ESP_LOGE(TAG, "Failed to generate MQTT parameters");
    //     vTaskDelete(NULL);
    //     return;
    // }

    // Thingsboard MQTT 连接参数，不需要生成，已经硬编码
    snprintf(clientId, sizeof(clientId), TB_CLIENT_ID);
    snprintf(username, sizeof(username), TB_USERNAME);
    snprintf(password, sizeof(password), TB_PASSWORD);
    
    // 配置 MQTT 客户端,生成 host
    // snprintf(ali_broker, sizeof(ali_broker), "%s.iot-as-mqtt.%s.aliyuncs.com", 
    //          MQTT_CRE_PRODUCT_KEY, MQTT_CRE_REGION_ID);      


    ESP_LOGI(TAG, "broker: %s", TB_BROKER);
    ESP_LOGI(TAG, "port: %d", TB_PORT);
    ESP_LOGI(TAG, "clientId: %s", clientId);
    ESP_LOGI(TAG, "username: %s", username);
    ESP_LOGI(TAG, "password: %s", password);   // 注意：生产环境不要打印密码

    // 配置MQTT客户端
    esp_mqtt_client_config_t mqtt_cfg = {
        .broker.address.uri = NULL,                 // 不使用uri方式，而是分别设置hostname和port
        .broker.address.hostname = TB_BROKER,          // Thingsboard MQTT接入地址
        .broker.address.port = TB_PORT,                 // 非加密端口，如需加密请使用8883并配置证书
        .broker.address.transport = MQTT_TRANSPORT_OVER_TCP,
        .credentials.client_id = clientId,
        .credentials.username = username,
        .credentials.authentication.password = password,
        .session.keepalive = 60,                     // 心跳间隔60秒
    };

    // 4. 初始化、注册事件回调、启动客户端
    mqtt_client = esp_mqtt_client_init(&mqtt_cfg);
    esp_mqtt_client_register_event(mqtt_client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
    esp_mqtt_client_start(mqtt_client);

    // 5. 循环中可以做定期发布消息等操作

    int msg_id = 0;
    while (1) {
            vTaskDelay(pdMS_TO_TICKS(10000)); // 每10秒发布一次示例数据
            if (mqtt_connected) {

            if (modbus_data_queue != NULL) {
                mqtt_update_modbus_sensor_data(mqtt_client, modbus_data_queue);
            } else {
                ESP_LOGW(TAG, "modbus_data_queue not ready, skip modbus data publish");
            }

            // 模拟采集电流和功率数据（实际请替换为真实读取）
            double current_value = 1.23;      // 示例电流值
            double power_value   = 4.56;       // 示例功率值

            // 构建上报的 JSON 字符串
            char payload[256];
            snprintf(payload, sizeof(payload),
            "{\"id\":\"%d\",\"version\":\"1.0\",\"params\":{"
            "\"Current\":%.2f,"
            "\"CurrentPower\":%.2f,"
            "\"ledSwitch\":%d"
            "}}",++msg_id, current_value, power_value, led_blink_task_get_state());
                     
                // 发布到属性上报 Topic
                char pub_topic[100];
                snprintf(pub_topic, sizeof(pub_topic), "/sys/%s/%s/thing/event/property/post", 
                        MQTT_CRE_PRODUCT_KEY, MQTT_CRE_DEVICE_NAME);
                

                int ret = esp_mqtt_client_publish(mqtt_client, pub_topic, payload, 0, 1, 0);
                if (ret >= 0)
                    ESP_LOGI(TAG, "Published property, msg_id=%d, payload=%s", msg_id, payload);
                else 
                    ESP_LOGE(TAG, "Publish failed, ret=%d", ret);

            } else {
                ESP_LOGW(TAG, "MQTT not connected, skip publishing");
            }
        }
}

void mqtt_task_init(void)
{
    xTaskCreate(mqtt_worker_task, "mqtt_worker", 4096, NULL, 4, NULL);
}


/**
 * @brief MQTT 事件回调函数，处理连接、断开、订阅、数据接收等事件
 */
static void mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data)
{
    esp_mqtt_event_handle_t event = event_data;
    esp_mqtt_client_handle_t client = event->client;

    switch (event->event_id) {
        case MQTT_EVENT_CONNECTED:
            ESP_LOGI(TAG, "MQTT_EVENT_CONNECTED: Successfully connected to Aliyun!");
            mqtt_connected = true;  //连接成功时设为 true
            // 连接成功后 订阅主题.
            // 订阅的Topic格式为：/sys/{productKey}/{deviceName}/thing/service/property/set
            char sub_topic[100];
            snprintf(sub_topic, sizeof(sub_topic), "/sys/%s/%s/thing/service/property/set", 
                     MQTT_CRE_PRODUCT_KEY, MQTT_CRE_DEVICE_NAME);
            int msg_id = esp_mqtt_client_subscribe(client, sub_topic, 1); // QoS 1
            ESP_LOGI(TAG, "Subscribed to %s, msg_id=%d", sub_topic, msg_id);

            // 订阅自定义topic get
            char custom_sub_topic[100];
            snprintf(custom_sub_topic, sizeof(custom_sub_topic), "/%s/%s/user/get",
                    MQTT_CRE_PRODUCT_KEY, MQTT_CRE_DEVICE_NAME);
            esp_mqtt_client_subscribe(client, custom_sub_topic, 1);
            ESP_LOGI(TAG, "Subscribed to custom topic: %s", custom_sub_topic);

            // 订阅自定义topic get/response (topic云端转发)
            snprintf(custom_sub_topic, sizeof(custom_sub_topic), "/%s/%s/user/get/response",
                    MQTT_CRE_PRODUCT_KEY, MQTT_CRE_DEVICE_NAME);
            esp_mqtt_client_subscribe(client, custom_sub_topic, 1);
            ESP_LOGI(TAG, "Subscribed to custom topic: %s", custom_sub_topic);            

            break;

        case MQTT_EVENT_DISCONNECTED:
            ESP_LOGW(TAG, "MQTT_EVENT_DISCONNECTED: Disconnected from Aliyun. Will retry...");
            mqtt_connected = false; //断开连接时设为 false
            break;

        case MQTT_EVENT_SUBSCRIBED:
            ESP_LOGI(TAG, "MQTT_EVENT_SUBSCRIBED, msg_id=%d", event->msg_id);
            break;

        case MQTT_EVENT_UNSUBSCRIBED:
            ESP_LOGI(TAG, "MQTT_EVENT_UNSUBSCRIBED, msg_id=%d", event->msg_id);
            break;

        case MQTT_EVENT_PUBLISHED:
            ESP_LOGI(TAG, "MQTT_EVENT_PUBLISHED, msg_id=%d", event->msg_id);
            break;

        case MQTT_EVENT_DATA:
            // 当收到订阅的主题消息,并打印
            ESP_LOGI(TAG, "MQTT_EVENT_DATA");
            printf("TOPIC: %.*s\r\n", event->topic_len, event->topic);
            printf("DATA: %.*s\r\n", event->data_len, event->data);
            bool topic_is_matched = false;
            // 解析接收到的JSON数据，并做出响应


            // 判断是否是属性设置 Topic property/set
            char expected_topic[100];

            if(topic_is_matched)
                break;
            snprintf(expected_topic, sizeof(expected_topic), "/sys/%s/%s/thing/service/property/set",
                    MQTT_CRE_PRODUCT_KEY, MQTT_CRE_DEVICE_NAME);
            
            if (strncmp(event->topic, expected_topic, event->topic_len) == 0) {
                topic_is_matched = 1;
                                
                //ESP_LOGI(TAG, "set topic receive is expected!");

                // 使用 cJSON 解析 ledSwitch
                cJSON *root = cJSON_Parse(event->data);
                if (root == NULL) {
                    ESP_LOGE(TAG, "Failed to parse JSON");
                    break; //跳出
                }
                
                // 获取 params 对象
                cJSON *params = cJSON_GetObjectItem(root, "params");
                if (params) {
                    bool new_state = false;
                    // 检查是否包含 ledSwitch 属性
                    cJSON *led_switch = cJSON_GetObjectItem(params, "ledSwitch");
                    if(NULL == led_switch)
                        ESP_LOGI(TAG, "cJSON_GetObjectItem fail");

                    if (cJSON_IsBool(led_switch)) {
                        new_state = cJSON_IsTrue(led_switch);
                    } else if (cJSON_IsNumber(led_switch)) {                        
                        new_state = (0 != led_switch->valueint);
                    } else {
                        ESP_LOGW(TAG, "LEDSwitch is neither bool nor number");
                        break;   //跳出
                    }


                    do                                    
                    {                       
                        ESP_LOGI(TAG, "Received ledSwitch = %d", new_state);
                        
                        // 调用 LED 控制函数
                        ESP_LOGI(TAG, "exec led_blink_task_ctl()");
                        led_blink_task_ctl(new_state);
                        
                        // 可选：立即上报一次属性，让云端确认状态已更新（推荐）
                        // 构造上报 JSON 并 publish 到属性上报 Topic
                        char pub_topic[100];
                        snprintf(pub_topic, sizeof(pub_topic), "/sys/%s/%s/thing/event/property/post",
                                MQTT_CRE_PRODUCT_KEY, MQTT_CRE_DEVICE_NAME);
                        char payload[128];
                        int msg_id = 1 + event->msg_id;
                        snprintf(payload, sizeof(payload),
                                "{\"id\":\"%d\",\"version\":\"1.0\",\"params\":{\"ledSwitch\":%d}}",
                                msg_id, new_state);
                        
                        int ret = esp_mqtt_client_publish(client, pub_topic, payload, 0, 1, 0);
                        if (ret >= 0)
                            ESP_LOGI(TAG, "Published property, msg_id=%d, payload=%s", msg_id, payload);
                        else 
                            ESP_LOGE(TAG, "Publish failed, ret=%d", ret);

                    }while (0);

                }else{
                    ESP_LOGE(TAG, "cJSON_GetObjectItem no have params!");      
                }

                if(root)
                    cJSON_Delete(root); //释放
            }
    

            // 判断是否是 自定义 /user/get Topic 并处理
            if(topic_is_matched)
                break;
            memset(expected_topic, 0, sizeof(expected_topic));
            snprintf(expected_topic, sizeof(expected_topic), "/%s/%s/user/get",
                    MQTT_CRE_PRODUCT_KEY, MQTT_CRE_DEVICE_NAME);            
            if (strncmp(event->topic, expected_topic, event->topic_len) == 0) {
                topic_is_matched = 1;
                process_json_custom_topic_get_command_input(client, event->data, event->data_len);
            }
            
            break;

        case MQTT_EVENT_ERROR:
            ESP_LOGE(TAG, "MQTT_EVENT_ERROR");
            if (event->error_handle->error_type == MQTT_ERROR_TYPE_TCP_TRANSPORT) {
                ESP_LOGE(TAG, "Last error code reported from esp-tls: 0x%x", event->error_handle->esp_tls_last_esp_err);
            }
            break;

        default:
            ESP_LOGI(TAG, "Other event id:%d", event->event_id);
            break;
    }
}

/**
 * @brief #{"type":"command","payload":{"action": "set_led","params":{"state":1}}}
 * 
 * @param data 
 * @param len 
 */
static void process_json_custom_topic_get_command_input(esp_mqtt_client_handle_t client, const char *data, int len)
{
    cJSON *root = cJSON_Parse(data);
    if (!root) {
        ESP_LOGE(TAG, "Failed to parse custom message JSON");
        return;
    }

    cJSON *type = cJSON_GetObjectItem(root, "type");
    cJSON *payload = cJSON_GetObjectItem(root, "payload");
    if (!type || !cJSON_IsString(type) || !payload) {
        ESP_LOGW(TAG, "Invalid custom message format");
        cJSON_Delete(root);
        return;
    }

    const char *type_str = type->valuestring;

    if (strcmp(type_str, "command") == 0) {
        // 处理命令
        cJSON *action = cJSON_GetObjectItem(payload, "action");
        cJSON *params = cJSON_GetObjectItem(payload, "params");
        if (action && cJSON_IsString(action) && params) {
            const char *action_str = action->valuestring;
            if (strcmp(action_str, "set_led") == 0) {
                cJSON *state = cJSON_GetObjectItem(params, "state");
                if (state && cJSON_IsNumber(state)) {
                    //执行 命令
                    //led_set_state(state->valueint != 0);
                    led_blink_task_ctl((bool) state->valueint);
                    ESP_LOGW(TAG, "exec custom_topic_get_command() cmd");
                    // 回复响应  update/response
                    ESP_LOGW(TAG, "exec custom_topic_update_response_output()");
                    process_json_custom_topic_update_response_output(client, "set_led", "success");
                }
            }
        }
    } else {
        ESP_LOGW(TAG, "Unknown message type: %s", type_str);
    }

    cJSON_Delete(root);
}

/**
 * @brief #{"type":"sensor","payload":{"temperature":25.5,"humidity":60}}
 * 
 * @param client 
 * @param temp 
 * @param hum 
 */
static void process_json_custom_topic_update_sensor_output(esp_mqtt_client_handle_t client, float temp, float hum)
{
    char topic[128];
    snprintf(topic, sizeof(topic), "/%s/%s/user/update/data", MQTT_CRE_PRODUCT_KEY, MQTT_CRE_DEVICE_NAME);

    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "type", "sensor");
    cJSON *payload = cJSON_CreateObject();
    cJSON_AddNumberToObject(payload, "temperature", temp);
    cJSON_AddNumberToObject(payload, "humidity", hum);
    cJSON_AddItemToObject(root, "payload", payload);

    char *json_str = cJSON_PrintUnformatted(root);
    esp_mqtt_client_publish(client, topic, json_str, 0, 1, 0);
    cJSON_free(json_str);
    cJSON_Delete(root);
}

/**
 * @brief #{"type":"response","payload":{"action":"set_led","result":"success"}}
 * 
 * @param client 
 * @param action 
 * @param result 
 */
static void process_json_custom_topic_update_response_output(esp_mqtt_client_handle_t client, const char *action, const char *result)
{
    char topic[128];
    snprintf(topic, sizeof(topic), "/%s/%s/user/update/response", MQTT_CRE_PRODUCT_KEY, MQTT_CRE_DEVICE_NAME);

    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "type", "response");
    cJSON *payload = cJSON_CreateObject();
    cJSON_AddStringToObject(payload, "action", action);
    cJSON_AddStringToObject(payload, "result", result);
    cJSON_AddItemToObject(root, "payload", payload);

    char *json_str = cJSON_PrintUnformatted(root);
    esp_mqtt_client_publish(client, topic, json_str, 0, 1, 0);
    cJSON_free(json_str);
    cJSON_Delete(root);
}


/**
 * @brief 处理 Modbus 传感器数据，并发布到 MQTT 上报 Topic
 * 
 * @param client 
 * @param msg 
 * @param topic 
 */
static void mqtt_publish_modbus_data_msg(esp_mqtt_client_handle_t client, modbus_data_msg_t *msg, const char* topic)
{
    static uint16_t msg_id = 0;

    if( topic == NULL || strlen(topic) == 0 ) {
        ESP_LOGE(TAG, "Invalid topic for publishing modbus sensor data");
        return;
    }
  
    cJSON *root = cJSON_CreateObject();
    if(msg->id == DEVICE_ENERGY){
        cJSON_AddNumberToObject(root, "current", ((int)(msg->current * 100)) / 100.0f); // 保留两位小数
        cJSON_AddNumberToObject(root, "power", ((int)(msg->power * 100)) / 100.0f); // 保留两位小数
        cJSON_AddNumberToObject(root, "energy", ((int)(msg->energy * 100)) / 100.0f); // 保留两位小数
        cJSON_AddNumberToObject(root, "energy_online", msg->is_online);

    }else if(msg->id == DEVICE_SHT30){
        // 保留两位小数
        cJSON_AddNumberToObject(root, "temp", ((int)(msg->temp_f * 100)) / 100.0f);
        cJSON_AddNumberToObject(root, "hum", ((int)(msg->hum_f * 100)) / 100.0f);
        cJSON_AddNumberToObject(root, "temp_online", msg->is_online);  
    }

    char *json_str = cJSON_PrintUnformatted(root);
    esp_mqtt_client_publish(client, topic, json_str, 0, 1, 0);
    cJSON_free(json_str);
    cJSON_Delete(root);

}



#if USE_ALI_MQTT_PUBLISH_MODBUS_DATA_MSG_DEMO
/**
 * @brief 处理 Modbus 传感器数据，并发布到 MQTT 上报 Topic
 * 
 * @param client 
 * @param action 
 * @param result 
 */
static void process_json_thing_model_topic_update_modbus_sensor_output(esp_mqtt_client_handle_t client, modbus_data_msg_t *msg)
{
    char topic[200];
    static uint16_t msg_id = 0;

    snprintf(topic, sizeof(topic), "/sys/%s/%s/thing/event/property/post", MQTT_CRE_PRODUCT_KEY, MQTT_CRE_DEVICE_NAME);
  
    cJSON *root = cJSON_CreateObject();
    cJSON_AddNumberToObject(root, "id", msg_id);
    cJSON_AddStringToObject(root, "version", "1.0");

    cJSON *params = cJSON_CreateObject();
    if(msg->id == DEVICE_ENERGY){
        cJSON_AddNumberToObject(params, "current", ((int)(msg->current * 100)) / 100.0f); // 保留两位小数
        cJSON_AddNumberToObject(params, "power", ((int)(msg->power * 100)) / 100.0f); // 保留两位小数
        cJSON_AddNumberToObject(params, "energy", ((int)(msg->energy * 100)) / 100.0f); // 保留两位小数
        cJSON_AddNumberToObject(params, "energy_online", msg->is_online);

    }else if(msg->id == DEVICE_SHT30){
        // 保留两位小数
        cJSON_AddNumberToObject(params, "temp", ((int)(msg->temp_f * 100)) / 100.0f);
        cJSON_AddNumberToObject(params, "hum", ((int)(msg->hum_f * 100)) / 100.0f);
        cJSON_AddNumberToObject(params, "temp_online", msg->is_online);  
    }
    cJSON_AddItemToObject(root, "params", params);

    char *json_str = cJSON_PrintUnformatted(root);
    esp_mqtt_client_publish(client, topic, json_str, 0, 1, 0);
    cJSON_free(json_str);
    cJSON_Delete(root);

}
#endif /* defined USE_ALI_MQTT_PUBLISH_MODBUS_DATA_MSG_DEMO */



/**
 * @brief 从 Modbus 数据队列读取数据，并调用处理函数发布到 MQTT
 * 
 * @param client 
 * @param modbus_queue_handle 
 */
static void mqtt_update_modbus_sensor_data(esp_mqtt_client_handle_t client, QueueHandle_t modbus_queue_handle)
{
    modbus_data_msg_t msg;
    // 循环接收所有可用消息，直到队列空
    while (xQueueReceive(modbus_queue_handle, &msg, 0) == pdTRUE) {
        if (msg.id == DEVICE_ENERGY) {
            ESP_LOGI(TAG, "Received Modbus data for Energy Meter: current=%.2f, power=%.2f, energy=%.2f", 
                    msg.current, msg.power, msg.energy);
        } else if (msg.id == DEVICE_SHT30) {
            ESP_LOGI(TAG, "Received Modbus data for SHT30 Sensor: temp=%.2f, hum=%.2f", 
                    msg.temp_f, msg.hum_f);
        } else {
            ESP_LOGI(TAG, "Received Modbus data for Unknown Device ID %d", msg.id);
            continue; // 跳过未知设备
        }
        // 每次接收后立即上报最新数据   
        mqtt_publish_modbus_data_msg(client, &msg, TB_TOPIC_TELEMETRY);
    }
}

