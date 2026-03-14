#ifndef MODBUS_PRV_H
#define MODBUS_PRV_H
#include <stdint.h>




// 枚举 CID（参数索引）
enum {
    // 电能表 CID
    CID_ENERGY_HOLD_VOLTAGE_REG = 0, // 0x2000 电压寄存器 2word
    CID_ENERGY_HOLD_CURRENT_REG,     // 0x2002 电流寄存器 2word ENERGY_
    CID_ENERGY_HOLD_POWER_REG,       // 0x2004 功率寄存器 2word
    CID_ENERGY_HOLD_ENERGY_REG,      // 0x4000 能量寄存器 2word

    // SHT30 CID
    CID_SHT30_HOLD_TEMP_REG,        // 0x0000 温度寄存器 1word ，需乘以0.1转换为实际温度值
    CID_SHT30_HOLD_HUM_REG,         // 0x0001 湿度寄存器 1word ，需乘以0.1转换为实际湿度值
    CID_SHT30_HOLD_TEMP_F_REG,      // 0x0002 温度寄存器 2word
    CID_SHT30_HOLD_HUM_F_REG,       // 0x0004 湿度寄存器 2word
    CID_MAX              // 数量
};


#define ENERGY_HOLDING_REG_BASE_ADDR_VOLTAGE    0x2000 // 电能表保持寄存器起始地址
#define ENERGY_HOLDING_REG_BASE_ADDR_ENERGY     0x4000 // 电能表保持寄存器起始地址
#define SHT30_HOLDING_REG_BASE_ADDR_TEMP_REG    0x0000 // SHT30保持寄存器起始地址

//定义保持寄存器结构体
#pragma pack(push, 1) //4字节对齐
typedef struct {
    float voltage;      //     CID_VOLTAGE_REG = 0, // 0x2000 电压寄存器 2word
    float current;      //     CID_CURRENT_REG,     // 0x2002 电流寄存器 2word
    float power;        //     CID_POWER_REG,       // 0x2004 功率寄存器 2word
    float energy;          //     CID_ENERGY_REG,      // 0x4000 能量寄 2word
} energy_holding_reg_params_t;
#pragma pack(pop)


#pragma pack(push, 1)
typedef struct {
    uint16_t temp_reg;     // 0x0000 温度寄存器 1word
    uint16_t hum_reg;     // 0x0001 湿度寄存器 1word
    float temp_f_reg;     // 0x0002 温度寄存器 2word
    float hum_f_reg;     // 0x0004 湿度寄存器 2word
} sht30_holding_reg_params_t;
#pragma pack(pop)



enum {
    SHT30_DEVCE_ADDR = 1,
    ENERGY_DEVICE_ADDR = 2 // Only one slave device used for the test (add other slave addresses here),
};


#define STR(fieldname) ((const char *)( fieldname ))

// 计算结构体成员偏移的宏，加1是为了防止非 2 字节对齐的成员导致的偏移量为0的情况，因为0通常被用来表示无效偏移
#define ENERGY_HOLD_OFFSET(field) ((uint16_t)(offsetof(energy_holding_reg_params_t, field) + 1)) //加1防止 非 2 字节对齐的成员
#define ENERGY_HOLD_REG_START(field) (ENERGY_HOLD_OFFSET(field) >> 1)                         // 计算读寄存器起始地址（规定寄存器 2 字节）
#define ENERGY_HOLD_REG_SIZE(field) (sizeof(((energy_holding_reg_params_t *)0)->field) >> 1)  // 计算读寄存器数量（规定寄存器 2 字节）
#define ENERGY_OPTS(min_val, max_val, step_val) { .opt1 = min_val, .opt2 = max_val, .opt3 = step_val }


#define SHT30_HOLD_OFFSET(field) ((uint16_t)(offsetof(sht30_holding_reg_params_t, field) + 1))
#define SHT30_HOLD_REG_START(field) (SHT30_HOLD_OFFSET(field) >> 1)                         // 计算读寄存器起始地址（规定寄存器 2 字节）
#define SHT30_HOLD_REG_SIZE(field) (sizeof(((sht30_holding_reg_params_t *)0)->field) >> 1)  // 计算读寄存器数量（规定寄存器 2 字节）
#define SHT30_OPTS(min_val, max_val, step_val) { .opt1 = min_val, .opt2 = max_val, .opt3 = step_val }


// 定义联合体：4字节数组 和 float 共享4字节内存
typedef union {
    uint8_t bytes[4];  // ABCD 4字节 A最高位，D最低位
    float value;       // 目标float变量
} mb_float32_bytes_converter_t;

// 硬件串口
#define MB_UART_PORT_NUM        UART_NUM_1          // 使用 UART1
#define MB_UART_TXD_PIN         GPIO_NUM_6          // TX 引脚
#define MB_UART_RXD_PIN         GPIO_NUM_7          // RX 引脚
#define MB_UART_RTS_PIN         -1                  // RS485 方向控制引脚
#define MB_BAUDRATE             9600                 // 请改为实际波特率

#endif // MODBUS_PRV_H










