#pragma once
#include "config.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

// ─── Declare globals as extern — defined ONCE in main.cpp ────────────────────
extern QueueHandle_t           xOBDQueue;
extern QueueHandle_t           xFaultQueue;
extern volatile SystemState_t  gSystemState;
extern volatile OBDData_t      gLatestOBD;
extern volatile FaultFlags_t   gLatestFaults;
extern portMUX_TYPE gDataMux;