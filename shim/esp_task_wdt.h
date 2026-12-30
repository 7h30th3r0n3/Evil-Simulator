#pragma once
#include "esp_err.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct { uint32_t timeout_ms; uint32_t idle_core_mask; bool trigger_panic; } esp_task_wdt_config_t;
esp_err_t esp_task_wdt_reset(void);
esp_err_t esp_task_wdt_status(void* task);
static inline esp_err_t esp_task_wdt_add(void*) { return 0; }
static inline esp_err_t esp_task_wdt_delete(void*) { return 0; }
static inline esp_err_t esp_task_wdt_init(const esp_task_wdt_config_t*) { return 0; }
static inline esp_err_t esp_task_wdt_reconfigure(const esp_task_wdt_config_t*) { return 0; }
static inline esp_err_t esp_task_wdt_deinit(void) { return 0; }
#ifdef __cplusplus
}
#endif
