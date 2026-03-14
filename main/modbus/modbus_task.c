#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "mbcontroller.h"
#include "driver/uart.h"
#include "driver/gpio.h"
#include "modbus_prv.h"




// 任务参数
#define MB_TASK_STACK_SIZE      4096
#define MB_TASK_PRIORITY        5
#define MB_POLL_INTERVAL_MS     5000                  // 每 5 秒读取一次

static const char *TAG = "modbus_task";
static energy_holding_reg_params_t energy_holding_reg_params;
static sht30_holding_reg_params_t sht30_holding_reg_params;
void read_all_device_data(void *ctx_master_handle);

// 参数描述符表
mb_parameter_descriptor_t device_parameters[] = {
    // 电能表参数描述符
    {
        CID_ENERGY_HOLD_VOLTAGE_REG, STR("Voltage"), STR("V"), ENERGY_DEVICE_ADDR, MB_PARAM_HOLDING,
        ENERGY_HOLD_REG_START(voltage) + ENERGY_HOLDING_REG_BASE_ADDR_VOLTAGE, ENERGY_HOLD_REG_SIZE(voltage),
        ENERGY_HOLD_OFFSET(voltage), PARAM_TYPE_FLOAT_CDAB, 4,
        ENERGY_OPTS(0, 1000, 0.1), PAR_PERMS_READ_WRITE_TRIGGER
    },
    {
        CID_ENERGY_HOLD_CURRENT_REG, STR("Current"), STR("A"), ENERGY_DEVICE_ADDR, MB_PARAM_HOLDING,
        ENERGY_HOLD_REG_START(current) + ENERGY_HOLDING_REG_BASE_ADDR_VOLTAGE, ENERGY_HOLD_REG_SIZE(current),
        ENERGY_HOLD_OFFSET(current), PARAM_TYPE_FLOAT_CDAB, 4,
        ENERGY_OPTS(0, 1000, 0.1), PAR_PERMS_READ_WRITE_TRIGGER
     },
    {
        CID_ENERGY_HOLD_POWER_REG, STR("Power"), STR("W"), ENERGY_DEVICE_ADDR, MB_PARAM_HOLDING,
        ENERGY_HOLD_REG_START(power) + ENERGY_HOLDING_REG_BASE_ADDR_VOLTAGE, ENERGY_HOLD_REG_SIZE(power),
        ENERGY_HOLD_OFFSET(power), PARAM_TYPE_FLOAT_CDAB, 4,
        ENERGY_OPTS(0, 1000, 0.1), PAR_PERMS_READ_WRITE_TRIGGER
    },
    {
        CID_ENERGY_HOLD_ENERGY_REG, STR("Energy"), STR("kWh"), ENERGY_DEVICE_ADDR, MB_PARAM_HOLDING,
        ENERGY_HOLDING_REG_BASE_ADDR_ENERGY, ENERGY_HOLD_REG_SIZE(energy),
        ENERGY_HOLD_OFFSET(energy), PARAM_TYPE_FLOAT_CDAB, 4,
        ENERGY_OPTS(0, 1000, 0.1), PAR_PERMS_READ_WRITE_TRIGGER
     },
    // SHT30 参数描述符
    {
        CID_SHT30_HOLD_TEMP_REG, STR("Temperature"), STR("°C"), SHT30_DEVCE_ADDR, MB_PARAM_HOLDING,
        SHT30_HOLD_REG_START(temp_reg) + SHT30_HOLDING_REG_BASE_ADDR_TEMP_REG, SHT30_HOLD_REG_SIZE(temp_reg),
        SHT30_HOLD_OFFSET(temp_reg), PARAM_TYPE_U16, 2,
        SHT30_OPTS(-40, 125, 0.1), PAR_PERMS_READ_WRITE_TRIGGER
     },
    {
        CID_SHT30_HOLD_HUM_REG, STR("Humidity"), STR("%rH"), SHT30_DEVCE_ADDR, MB_PARAM_HOLDING,
        SHT30_HOLD_REG_START(hum_reg) + SHT30_HOLDING_REG_BASE_ADDR_TEMP_REG, SHT30_HOLD_REG_SIZE(hum_reg),
        SHT30_HOLD_OFFSET(hum_reg), PARAM_TYPE_U16, 2,
        SHT30_OPTS(0, 100, 0.1), PAR_PERMS_READ_WRITE_TRIGGER
     },
    {
        CID_SHT30_HOLD_TEMP_F_REG, STR("Temperature_F"), STR("°F"), SHT30_DEVCE_ADDR, MB_PARAM_HOLDING,
        SHT30_HOLD_REG_START(temp_f_reg) + SHT30_HOLDING_REG_BASE_ADDR_TEMP_REG, SHT30_HOLD_REG_SIZE(temp_f_reg),
        SHT30_HOLD_OFFSET(temp_f_reg), PARAM_TYPE_FLOAT_CDAB, 4,
        SHT30_OPTS(-40, 125, 0.1), PAR_PERMS_READ_WRITE_TRIGGER
     },
    {
        CID_SHT30_HOLD_HUM_F_REG, STR("Humidity_F"), STR("%rH"), SHT30_DEVCE_ADDR, MB_PARAM_HOLDING,
        SHT30_HOLD_REG_START(hum_f_reg) + SHT30_HOLDING_REG_BASE_ADDR_TEMP_REG, SHT30_HOLD_REG_SIZE(hum_f_reg),
        SHT30_HOLD_OFFSET(hum_f_reg), PARAM_TYPE_FLOAT_CDAB, 4,
        SHT30_OPTS(0, 100, 0.1), PAR_PERMS_READ_WRITE_TRIGGER
     }


};


// 计算参数个数
const uint16_t num_device_parameters = sizeof(device_parameters) / sizeof(device_parameters[0]);

// Modbus 主站句柄
static void *master_handle = NULL;    // master handle 设备句柄



//  通信参数结构体
mb_communication_info_t comm = {
    .ser_opts.port = MB_UART_PORT_NUM,
    .ser_opts.mode = MB_RTU,                     // RTU 模式
    .ser_opts.baudrate = MB_BAUDRATE,
    .ser_opts.parity = MB_PARITY_NONE,           // 无校验
    .ser_opts.uid = 0,                            // 主站地址（通常为 0）
    .ser_opts.response_tout_ms = 1000,            // 响应超时（ms）
    .ser_opts.data_bits = UART_DATA_8_BITS,
    .ser_opts.stop_bits = UART_STOP_BITS_1
};



/**
 * @brief 获取参数实例指针（根据描述符中的偏移量）,传入实例化参数描述符的基地址和参数描述符
 */
static void *master_get_param_data_energy(const energy_holding_reg_params_t* my_holding_reg_params,
    const mb_parameter_descriptor_t *param_descriptor)
{
    assert(param_descriptor != NULL);
    void *instance_ptr = NULL;
    if (param_descriptor->param_offset != 0) {
        switch (param_descriptor->mb_param_type) {
        case MB_PARAM_HOLDING:
        case MB_PARAM_INPUT:
            instance_ptr = ((void *)my_holding_reg_params + param_descriptor->param_offset - 1);
            break;
        default:
            instance_ptr = NULL;
            break;
        }
    } else {
        ESP_LOGE(TAG, "Wrong parameter offset for CID #%u", (unsigned)param_descriptor->cid);
        assert(instance_ptr != NULL);
    }
    return instance_ptr;
}

/**
 * @brief 获取参数实例指针（根据描述符中的偏移量）,传入实例化参数描述符的基地址和参数描述符
 */
static void *master_get_param_data_sht30(const sht30_holding_reg_params_t *my_holding_reg_params,
    const mb_parameter_descriptor_t *param_descriptor)
{
    assert(param_descriptor != NULL);
    void *instance_ptr = NULL;
    if (param_descriptor->param_offset != 0) {
        switch (param_descriptor->mb_param_type) {
        case MB_PARAM_HOLDING:
        case MB_PARAM_INPUT:
            instance_ptr = ((void *)my_holding_reg_params + param_descriptor->param_offset - 1);
            break;
        default:
            instance_ptr = NULL;
            break;
        }
    } else {
        ESP_LOGE(TAG, "Wrong parameter offset for CID #%u", (unsigned)param_descriptor->cid);
        assert(instance_ptr != NULL);
    }
    return instance_ptr;
}



/**
 * @brief 初始化 Modbus 主站
 */
static esp_err_t master_init(mb_communication_info_t *comm, void **ctx, 
    const mb_parameter_descriptor_t *descriptor, const uint16_t num_elements)
{
    if(comm == NULL) {
        ESP_LOGE(TAG, "Invalid communication info");
        return ESP_ERR_INVALID_ARG;
    }

    // 创建 Modbus 主站串行控制器,安装uart驱动
    esp_err_t err = mbc_master_create_serial(comm, ctx);
     if (err != ESP_OK || *ctx == NULL) {
        ESP_LOGE(TAG, "mbc_master_create_serial failed, err=0x%x", err);
        return err;
    }

     // 设置 UART 引脚
    err = uart_set_pin(MB_UART_PORT_NUM, MB_UART_TXD_PIN, MB_UART_RXD_PIN,
                       MB_UART_RTS_PIN, UART_PIN_NO_CHANGE);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "uart_set_pin failed, err=0x%x", err);
        return err;
    }

    // 设置 UART 模式为 RS485 半双工
    err = uart_set_mode(MB_UART_PORT_NUM, UART_MODE_RS485_HALF_DUPLEX);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "uart_set_mode failed, err=0x%x", err);
        return err;
    }


    //  设置参数描述符表（将 CID 与寄存器映射关联）
    err = mbc_master_set_descriptor(*ctx, descriptor, num_elements);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "mbc_master_set_descriptor failed, err=0x%x", err);
        return err;
    }

    //  启动 Modbus 主站
    err = mbc_master_start(*ctx);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "mbc_master_start failed, err=0x%x", err);
        return err;
    }

    ESP_LOGI(TAG, "Modbus master initialized successfully.");
    return ESP_OK;
}


/**
 * @brief Modbus 主站任务：周期读取寄存器并打印值
 */
void modbus_master_task(void *pvParameters)
{
    esp_err_t err = ESP_OK;
    
    // 初始化 Modbus 主站
    err = master_init(&comm, &master_handle, device_parameters, num_device_parameters);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Master init failed, delete task.");
        vTaskDelete(NULL);
    }


    while (1) 
    {
        
        read_all_device_data(master_handle);

        vTaskDelay(pdMS_TO_TICKS(MB_POLL_INTERVAL_MS));       
    }
}


void modbus_task_init(void)
{
    esp_log_level_set("modbus_task", ESP_LOG_INFO);
    xTaskCreate(modbus_master_task, "modbus_task", MB_TASK_STACK_SIZE, NULL, MB_TASK_PRIORITY, NULL);
}


//通过 CID获取数据并解析和打印的函数
void read_all_device_data(void *ctx_master_handle)
{
    esp_err_t err = ESP_OK;
    const mb_parameter_descriptor_t *param_descriptor = NULL;

    for (uint16_t cid = 0; cid < CID_MAX; cid++)
    {
        
        // 获取 CID_TEST_REG 的描述符信息
        err = mbc_master_get_cid_info(ctx_master_handle, cid, &param_descriptor);
        if (err != ESP_OK || param_descriptor == NULL) {
            ESP_LOGE(TAG, "Failed to get CID info, err=0x%x", err);
            vTaskDelay(pdMS_TO_TICKS(1000));
            continue;
        }

        // 区别设备地址，获取对应设备的参数实例指针,根据从站地址选择正确的存储结构体
        void *temp_data_ptr = NULL;
        if (param_descriptor->mb_slave_addr == ENERGY_DEVICE_ADDR) {
            temp_data_ptr = master_get_param_data_energy(&energy_holding_reg_params, param_descriptor);
        }
        else if (param_descriptor->mb_slave_addr == SHT30_DEVCE_ADDR) {
            temp_data_ptr = master_get_param_data_sht30(&sht30_holding_reg_params, param_descriptor);
        }
        else {
            ESP_LOGW(TAG, "Unknown slave addr 0x%02x for cid=%d", param_descriptor->mb_slave_addr, cid);
            continue;
        }


        if (temp_data_ptr == NULL) {
            ESP_LOGE(TAG, "Failed to get parameter data pointer");
            continue;
        }

    
        // 读取参数值,把读取到的值存储到参数实例指针指向的地址,mbc_master_get_parameter会发起总线请求响应
        uint8_t type = 0;
        err = mbc_master_get_parameter(ctx_master_handle, cid,
                                        (uint8_t *)temp_data_ptr, &type);
        if (err == ESP_OK) {
            if ((param_descriptor->mb_slave_addr == SHT30_DEVCE_ADDR) && (param_descriptor->param_type == PARAM_TYPE_U16))
            {

                if((param_descriptor->cid == CID_SHT30_HOLD_TEMP_REG) || 
                (param_descriptor->cid == CID_SHT30_HOLD_HUM_REG))  // 温湿度寄存器的值乘以0.1转换为实际温湿度值
                {
                    float value_f = 0.1 * (*(uint16_t *)temp_data_ptr);

                    ESP_LOGI(TAG, "%p Characteristic #%d %s (%s) value = %.2f read successful.",
                            ctx_master_handle,
                            (int)param_descriptor->cid,
                            (char *)param_descriptor->param_key,
                            (char *)param_descriptor->param_units,
                            value_f);
                }else // 其他寄存器直接打印原始值
                {
                    ESP_LOGI(TAG, "%p Characteristic #%d %s (%s) value = 0x%04X read successful.",
                            ctx_master_handle,
                            (int)param_descriptor->cid,
                            (char *)param_descriptor->param_key,
                            (char *)param_descriptor->param_units,
                            *(uint16_t *)temp_data_ptr);
                }
                
            }
            else if ((param_descriptor->mb_slave_addr == SHT30_DEVCE_ADDR) && (param_descriptor->param_type == PARAM_TYPE_FLOAT_CDAB))
            {
                float value = 0;

                //字节序转换，Modbus组件会根据param_type正确解析大端数据并转换为本地小端浮点数值
                // 手动验证，寄存器低地址→高地址：32 b1 b7 41
                // 需要的格式是  b7 41 32 b1   得出 CDAB 字节序的浮点数
                //mb_float32_bytes_converter_t float_data_ptr;
                // float_data_ptr.bytes[0] = ((uint8_t *)temp_data_ptr)[2];
                // float_data_ptr.bytes[1] = ((uint8_t *)temp_data_ptr)[3];
                // float_data_ptr.bytes[2] = ((uint8_t *)temp_data_ptr)[0];
                // float_data_ptr.bytes[3] = ((uint8_t *)temp_data_ptr)[1];
                // value = float_data_ptr.value;

                value = *(float *)temp_data_ptr;

                ESP_LOGI(TAG, "%p Characteristic #%d %s (%s) value = %.2f read successful.",
                        ctx_master_handle,
                        (int)param_descriptor->cid,
                        (char *)param_descriptor->param_key,
                        (char *)param_descriptor->param_units,
                        value);

            }else if (param_descriptor->mb_slave_addr == ENERGY_DEVICE_ADDR  && (param_descriptor->param_type == PARAM_TYPE_FLOAT_CDAB))
            {
                float value = 0;

                // mb_float32_bytes_converter_t float_data_ptr;
                // // 对于电能表参数，直接打印解析后的浮点值 ，测试发现是 CDAB 字节序
                // float_data_ptr.bytes[0] = ((uint8_t *)temp_data_ptr)[2];
                // float_data_ptr.bytes[1] = ((uint8_t *)temp_data_ptr)[3];
                // float_data_ptr.bytes[2] = ((uint8_t *)temp_data_ptr)[0];
                // float_data_ptr.bytes[3] = ((uint8_t *)temp_data_ptr)[1];
                // value = float_data_ptr.value;

                if(param_descriptor->cid == CID_ENERGY_HOLD_POWER_REG) // 功率寄存器的值乘以1000转换为千瓦
                    value = 1000 * (*(float *)temp_data_ptr);
                else
                    value = *(float *)temp_data_ptr;

                ESP_LOGI(TAG, "%p Characteristic #%d %s (%s) value = %.2f read successful.",
                        ctx_master_handle,
                        (int)param_descriptor->cid,
                        (char *)param_descriptor->param_key,
                        (char *)param_descriptor->param_units,
                        value);  

            }else
            {
                ESP_LOGW(TAG, "Unsupported parameter type for CID #%d", (int)cid);
                continue;
            }
            
            

        } else {
            ESP_LOGW(TAG, "Read failed for CID #%d, err=0x%x (%s)", cid, err, esp_err_to_name(err));
        }

    }



}
