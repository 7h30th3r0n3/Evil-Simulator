#pragma once
// Cooperative stand-in for FreeRTOS: every task is an Emscripten fiber (src/rt.cpp).
#include <stdint.h>
#include <stddef.h>
typedef int BaseType_t; typedef unsigned int UBaseType_t; typedef uint32_t TickType_t; typedef uint8_t StackType_t;
typedef struct { int d; } portMUX_TYPE; typedef struct { uint8_t d[64]; } StaticTask_t, StaticQueue_t, StaticSemaphore_t;
#define portMUX_INITIALIZER_UNLOCKED {0}
#define portMUX_INITIALIZE(m) ((void)(m))
#define portMAX_DELAY 0xffffffffUL
#define portTICK_PERIOD_MS 1
#define portTICK_RATE_MS 1
#define configTICK_RATE_HZ 1000
#define configMAX_PRIORITIES 25
#define pdMS_TO_TICKS(ms) ((TickType_t)(ms))
#define pdTICKS_TO_MS(t) ((uint32_t)(t))
#define pdTRUE 1
#define pdFALSE 0
#define pdPASS 1
#define pdFAIL 0
#define errQUEUE_FULL 0
#define tskNO_AFFINITY 0x7fffffff
#define tskIDLE_PRIORITY 0
#define portENTER_CRITICAL(m) ((void)(m))
#define portEXIT_CRITICAL(m) ((void)(m))
#define portENTER_CRITICAL_ISR(m) ((void)(m))
#define portEXIT_CRITICAL_ISR(m) ((void)(m))
#define portENTER_CRITICAL_SAFE(m) ((void)(m))
#define portEXIT_CRITICAL_SAFE(m) ((void)(m))
#define taskENTER_CRITICAL(m) ((void)(m))
#define taskEXIT_CRITICAL(m) ((void)(m))
#define portYIELD_FROM_ISR(...) ((void)0)
#define portDISABLE_INTERRUPTS() ((void)0)
#define portENABLE_INTERRUPTS() ((void)0)
#define taskDISABLE_INTERRUPTS() ((void)0)
#define taskENABLE_INTERRUPTS() ((void)0)
#define xPortInIsrContext() 0
