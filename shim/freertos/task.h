#pragma once
#include "FreeRTOS.h"
struct SimTask; typedef struct SimTask* TaskHandle_t; typedef void (*TaskFunction_t)(void*);
typedef enum { eRunning, eReady, eBlocked, eSuspended, eDeleted, eInvalid } eTaskState;
#ifdef __cplusplus
extern "C" {
#endif
BaseType_t xTaskCreatePinnedToCore(TaskFunction_t fn, const char* name, uint32_t stack, void* arg, UBaseType_t prio, TaskHandle_t* out, BaseType_t core);
BaseType_t xTaskCreate(TaskFunction_t fn, const char* name, uint32_t stack, void* arg, UBaseType_t prio, TaskHandle_t* out);
void vTaskDelete(TaskHandle_t t);
void vTaskDelay(TickType_t t);
void vTaskDelayUntil(TickType_t* prev, TickType_t inc);
void vTaskSuspend(TaskHandle_t t);
void vTaskResume(TaskHandle_t t);
void vTaskPrioritySet(TaskHandle_t t, UBaseType_t p);
UBaseType_t uxTaskPriorityGet(TaskHandle_t t);
TickType_t xTaskGetTickCount(void);
TaskHandle_t xTaskGetCurrentTaskHandle(void);
TaskHandle_t xTaskGetHandle(const char* name);
UBaseType_t uxTaskGetStackHighWaterMark(TaskHandle_t t);
char* pcTaskGetName(TaskHandle_t t);
eTaskState eTaskGetState(TaskHandle_t t);
uint32_t ulTaskNotifyTake(BaseType_t clear, TickType_t wait);
BaseType_t xTaskNotifyGive(TaskHandle_t t);
void vTaskNotifyGiveFromISR(TaskHandle_t t, BaseType_t* w);
#define taskYIELD() vTaskDelay(0)
#ifdef __cplusplus
}
#endif
