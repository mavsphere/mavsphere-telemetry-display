#pragma once
typedef void* SemaphoreHandle_t; typedef void(*TaskFunction_t)(void*);
#define portMAX_DELAY 0xffffffff
#define pdTRUE 1
#define pdMS_TO_TICKS(x) (x)
