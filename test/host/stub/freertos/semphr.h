#pragma once
#include "FreeRTOS.h"
static inline SemaphoreHandle_t xSemaphoreCreateMutex(){return (void*)1;}
static inline int xSemaphoreTake(SemaphoreHandle_t,unsigned){return 1;} static inline void xSemaphoreGive(SemaphoreHandle_t){}
