#ifndef MODBUS_TASK_H
#define MODBUS_TASK_H
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
typedef enum {
    DEVICE_ENERGY,
    DEVICE_SHT30
} mb_device_id_t;

typedef struct {
    mb_device_id_t id;  // 设备标识
    bool is_online; // 当前是否在线
    // 电能表参数
    //float voltage;
    float current;
    float power;
    float energy;
    // 温湿度参数
    //float temp;
    //float hum;
    float temp_f;
    float hum_f;
} modbus_data_msg_t;


void modbus_master_task(void *pvParameters);
void modbus_task_init(void);

extern QueueHandle_t modbus_data_queue; // 用于存储读取到的数据的队列句柄
#define MB_USE_DEBUG_LOG 1 // 1: 使能调试日志，打印读取到的参数值；0: 关闭日志

#endif // MODBUS_TASK_H










