#ifndef OTA_TASK_H
#define OTA_TASK_H

#include "esp_err.h"


void ota_task_init(void);
void ota_trigger_upgrade_start(void);
extern char g_ota_url[256];
const char* get_app_version(void);
#endif // OTA_TASK_H