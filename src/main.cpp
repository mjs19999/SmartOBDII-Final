#include <Arduino.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include "config.h"
#include "globals.h"
#include "obd_client.h"
#include "rule_engine.h"
#include "alert_manager.h"
#include "web_server.h"

// ─── Global definitions ───────────────────────────────────────────────────────
QueueHandle_t           xOBDQueue     = nullptr;
QueueHandle_t           xFaultQueue   = nullptr;
volatile SystemState_t  gSystemState  = STATE_INIT;
volatile OBDData_t      gLatestOBD    = {};
volatile FaultFlags_t   gLatestFaults = {};
portMUX_TYPE            gDataMux      = portMUX_INITIALIZER_UNLOCKED;

void setupDualWiFi() {
    // Step 1 — set dual mode before any begin()
    WiFi.mode(WIFI_AP_STA);

    // Step 2 — start our own AP (laptop/phone connects here)
    WiFi.softAP(AP_SSID, AP_PASSWORD);
    Serial.printf("[AP]  Started: SSID='%s' IP=%s\n",
                  AP_SSID,
                  WiFi.softAPIP().toString().c_str());

    // Step 3 — connect to ELM327's AP as station
    Serial.printf("[STA] Connecting to ELM327 AP: %s\n", ELM327_SSID);
    WiFi.begin(ELM327_SSID, ELM327_PASSWORD);

    uint8_t retries = 0;
    while (WiFi.status() != WL_CONNECTED && retries < 30) {
        vTaskDelay(pdMS_TO_TICKS(500));
        Serial.print(".");
        retries++;
    }

    if (WiFi.status() == WL_CONNECTED) {
        Serial.printf("\n[STA] Connected to ELM327 AP. ESP32 IP: %s\n",
                      WiFi.localIP().toString().c_str());
    } else {
        Serial.println("\n[STA] Could not reach ELM327 AP — OBD task will retry.");
        // Don't reboot — AP is still up, dashboard still works
        // OBD task has its own reconnect loop
    }
}

void setup() {
    Serial.begin(115200);
    Serial.println("\n[BOOT] Smart OBD-II Dashboard — SWE555");

    setupDualWiFi();

    xOBDQueue   = xQueueCreate(OBD_QUEUE_SIZE,  sizeof(OBDData_t));
    xFaultQueue = xQueueCreate(FAULT_QUEUE_SIZE, sizeof(FaultFlags_t));
    configASSERT(xOBDQueue);
    configASSERT(xFaultQueue);

    xTaskCreatePinnedToCore(taskOBDAcquire,   "OBD_Acquire", STACK_OBD,   nullptr, PRIORITY_OBD_ACQUIRE, nullptr, 1);
    xTaskCreatePinnedToCore(taskRuleEngine,   "Rule_Engine", STACK_RULES, nullptr, PRIORITY_RULE_ENGINE, nullptr, 1);
    xTaskCreatePinnedToCore(taskAlertManager, "Alert_Mgr",   STACK_ALERT, nullptr, PRIORITY_ALERT,       nullptr, 0);
    xTaskCreatePinnedToCore(taskWebPublish,   "Web_Publish", STACK_WEB,   nullptr, PRIORITY_WEB_PUBLISH, nullptr, 0);

    Serial.println("[BOOT] All tasks created.");
}

void loop() {
    vTaskDelay(pdMS_TO_TICKS(10000));
}