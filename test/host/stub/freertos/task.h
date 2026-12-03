#pragma once
#include "FreeRTOS.h"
extern TaskFunction_t captured_task;
struct StopTask{};
static inline int xTaskCreatePinnedToCore(TaskFunction_t f,const char*,int,void*,int,void*,int){captured_task=f;return 1;}
static inline void vTaskDelay(int){throw StopTask();}
