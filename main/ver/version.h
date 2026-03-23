#ifndef VERSION_H
#define VERSION_H

#ifdef __cplusplus
extern "C" {
#endif

// 固件版本号宏
#define VER_FW_VERSION_MAJOR 1
#define VER_FW_VERSION_MINOR 0
#define VER_FW_VERSION_PATCH 0


/**
 * @brief 获取固件版本字符串
 * @return 版本号字符串，如 "1.0.0"
 */
const char* get_firmware_version(void);

#ifdef __cplusplus
}
#endif

#endif /* VERSION_H */
