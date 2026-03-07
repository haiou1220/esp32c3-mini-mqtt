#ifndef MQTT_AIOT_SIGN_H
#define MQTT_AIOT_SIGN_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 生成阿里云 MQTT 连接参数
 * @param productKey    产品密钥
 * @param deviceName    设备名称
 * @param deviceSecret  设备密钥
 * @param clientId      输出缓冲区，至少150字节
 * @param username      输出缓冲区，至少64字节
 * @param password      输出缓冲区，至少65字节
 * @return 0 成功，非0 失败
 */
int aiotMqttSign(const char *productKey, const char *deviceName, const char *deviceSecret,
                 char clientId[150], char username[64], char password[65]);

#ifdef __cplusplus
}
#endif

#endif // MQTT_AIOT_SIGN_H