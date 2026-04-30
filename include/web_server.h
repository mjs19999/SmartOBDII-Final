#pragma once
#include <Arduino.h>
#include <ESPAsyncWebServer.h>
#include <ArduinoJson.h>
#include "config.h"

class OBDWebServer {
public:
    OBDWebServer(uint16_t port = 80);
    void begin();
    void broadcastData(const OBDData_t &obd, const FaultFlags_t &faults, SystemState_t state);

private:
    AsyncWebServer    _server;
    AsyncWebSocket    _ws;
    void              onWsEvent(AsyncWebSocket* server, AsyncWebSocketClient* client,
                                AwsEventType type, void* arg, uint8_t* data, size_t len);
};

void taskWebPublish(void* pvParameters);

