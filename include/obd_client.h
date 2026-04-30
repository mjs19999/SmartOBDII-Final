#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include "config.h"

class OBDClient {
public:
    OBDClient();
    bool     connect();
    void     disconnect();
    bool     isConnected();
    bool     queryPID(uint8_t pid, float &result);
    bool     readAllPIDs(OBDData_t &data);
    uint32_t getLastSuccessMs();

private:
    WiFiClient _client;
    uint32_t   _lastSuccessMs;

    bool     sendCommand(const char* cmd, char* response, size_t maxLen, uint32_t timeoutMs = 500);
    float    parsePID(uint8_t pid, const char* response);
    void     initELM();
};

// ─── FreeRTOS Task Declaration ────────────────────────────────────────────────
void taskOBDAcquire(void* pvParameters);