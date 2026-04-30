#include "web_server.h"
#include "globals.h"
#include "LittleFS.h"

static const char* STATE_NAMES[] = {
    "INIT", "CONNECTING", "MONITORING", "ALERT", "ERROR_RECOVERY"
};

OBDWebServer::OBDWebServer(uint16_t port)
    : _server(port), _ws("/ws") {}

void OBDWebServer::begin() {
    if (!LittleFS.begin(true)) {
        Serial.println("[WEB] LittleFS mount failed!");
        return;
    }

    _ws.onEvent([this](AsyncWebSocket* s, AsyncWebSocketClient* c,
                        AwsEventType t, void* a, uint8_t* d, size_t l) {
        if (t == WS_EVT_CONNECT) {
            Serial.printf("[WS] Client #%u connected\n", c->id());
        } else if (t == WS_EVT_DISCONNECT) {
            Serial.printf("[WS] Client #%u disconnected\n", c->id());
        }
    });

    _server.addHandler(&_ws);

    _server.on("/", HTTP_GET, [](AsyncWebServerRequest* req) {
        req->send(LittleFS, "/index.html", "text/html");
    });

    _server.on("/data", HTTP_GET, [](AsyncWebServerRequest* req) {
        // Safe snapshot using task-level critical section
        OBDData_t     obd;
        FaultFlags_t  faults;
        SystemState_t state;

        portENTER_CRITICAL(&gDataMux);
        memcpy(&obd,    (void*)&gLatestOBD,    sizeof(OBDData_t));
        memcpy(&faults, (void*)&gLatestFaults, sizeof(FaultFlags_t));
        state = gSystemState;
        portEXIT_CRITICAL(&gDataMux);

        JsonDocument doc;
        doc["rpm"]      = obd.rpm;
        doc["speed"]    = obd.speed;
        doc["coolant"]  = obd.coolantTemp;
        doc["throttle"] = obd.throttle;
        doc["state"]    = STATE_NAMES[(int)state];
        doc["faults"]   = faults.activeCount;

        String json;
        serializeJson(doc, json);
        req->send(200, "application/json", json);
    });

    _server.begin();
    Serial.printf("[WEB] Server started at http://%s\n",
                  WiFi.softAPIP().toString().c_str());
}

void OBDWebServer::broadcastData(const OBDData_t &obd,
                                  const FaultFlags_t &faults,
                                  SystemState_t state) {
    if (_ws.count() == 0) return;

    JsonDocument doc;
    doc["rpm"]      = obd.rpm;
    doc["speed"]    = obd.speed;
    doc["coolant"]  = obd.coolantTemp;
    doc["throttle"] = obd.throttle;
    doc["state"]    = STATE_NAMES[(int)state];

    JsonArray faultArr = doc["faults"].to<JsonArray>();
    if (faults.overheatCritical) faultArr.add("CRITICAL_OVERHEAT");
    if (faults.overheatWarning)  faultArr.add("OVERHEAT_WARNING");
    if (faults.redlineRPM)       faultArr.add("REDLINE_RPM");
    if (faults.highRPM)          faultArr.add("HIGH_RPM_SUSTAINED");
    if (faults.aggressiveAccel)  faultArr.add("AGGRESSIVE_ACCEL");
    if (faults.overspeed)        faultArr.add("OVERSPEED");
    if (faults.obdTimeout)       faultArr.add("OBD_TIMEOUT");

    String json;
    serializeJson(doc, json);
    _ws.textAll(json);
    _ws.cleanupClients();
}

void taskWebPublish(void* pvParameters) {
    OBDWebServer webServer(80);
    webServer.begin();

    TickType_t xLastWakeTime = xTaskGetTickCount();

    for (;;) {
        // ── Safe snapshot of volatile globals ────────────────────────────────
        OBDData_t     obd;
        FaultFlags_t  faults;
        SystemState_t state;

        portENTER_CRITICAL(&gDataMux);
        memcpy(&obd,    (void*)&gLatestOBD,    sizeof(OBDData_t));
        memcpy(&faults, (void*)&gLatestFaults, sizeof(FaultFlags_t));
        state = gSystemState;
        portEXIT_CRITICAL(&gDataMux);

        webServer.broadcastData(obd, faults, state);

        vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(WEB_PUBLISH_MS));
    }
}