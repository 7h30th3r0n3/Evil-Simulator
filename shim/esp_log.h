#pragma once
typedef enum { ESP_LOG_NONE, ESP_LOG_ERROR, ESP_LOG_WARN, ESP_LOG_INFO, ESP_LOG_DEBUG, ESP_LOG_VERBOSE } esp_log_level_t;
#define ESP_LOGE(t, ...) ((void)0)
#define ESP_LOGW(t, ...) ((void)0)
#define ESP_LOGI(t, ...) ((void)0)
#define ESP_LOGD(t, ...) ((void)0)
#define ESP_LOGV(t, ...) ((void)0)
#define log_e(...) ((void)0)
#define log_w(...) ((void)0)
#define log_i(...) ((void)0)
#define log_d(...) ((void)0)
#define log_v(...) ((void)0)
#define log_n(...) ((void)0)
static inline void esp_log_level_set(const char*, esp_log_level_t) {}
static inline const char* pathToFileName(const char* p) { const char* r = p; for (; *p; p++) if (*p == '/') r = p + 1; return r; }
