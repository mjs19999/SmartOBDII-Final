#include "obd_client.h"
#include "globals.h"
#include <string.h>

OBDClient::OBDClient() : _lastSuccessMs(0) {}

bool OBDClient::connect() {
    Serial.printf("[OBD] Connecting to %s:%d\n", OBD_HOST, OBD_PORT);
    if (!_client.connect(OBD_HOST, OBD_PORT)) {
        Serial.println("[OBD] TCP connect FAILED");
        return false;
    }
    initELM();
    Serial.println("[OBD] Connected to ELM327");
    return true;
}

void OBDClient::disconnect() {
    _client.stop();
}

bool OBDClient::isConnected() {
    return _client.connected();
}

uint32_t OBDClient::getLastSuccessMs() {
    return _lastSuccessMs;
}

void OBDClient::initELM() {
    char resp[64];
    // Reset and configure ELM327
    sendCommand("ATZ\r",    resp, sizeof(resp), 1500); // reset
    sendCommand("ATE0\r",   resp, sizeof(resp));        // echo off
    sendCommand("ATL0\r",   resp, sizeof(resp));        // linefeeds off
    sendCommand("ATS0\r",   resp, sizeof(resp));        // spaces off
    sendCommand("ATSP0\r",  resp, sizeof(resp));        // auto-detect protocol
    Serial.println("[OBD] ELM327 initialized");
}

bool OBDClient::sendCommand(const char* cmd, char* response, size_t maxLen, uint32_t timeoutMs) {
    if (!_client.connected()) return false;
    _client.print(cmd);

    uint32_t start = millis();
    size_t   idx   = 0;
    while (millis() - start < timeoutMs) {
        while (_client.available() && idx < maxLen - 1) {
            char c = _client.read();
            if (c == '>') goto done;   // ELM327 prompt = response complete
            if (c != '\r') response[idx++] = c;
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
done:
    response[idx] = '\0';
    return idx > 0;
}

float OBDClient::parsePID(uint8_t pid, const char* response) {
    // Responses are hex strings, e.g. "4105 7B" for coolant (PID 05 = 0x7B = 123 - 40 = 83°C)
    // Find data bytes after the mode/PID echo
    const char* ptr = response;
    // Skip mode byte (41) and PID byte
    char search[8];
    snprintf(search, sizeof(search), "41%02X", pid);
    ptr = strstr(response, search);
    if (!ptr) return -1.0f;
    ptr += 4; // skip "41XX"

    uint8_t A = 0, B = 0;
    char byteStr[3] = {0};

    // Parse byte A
    while (*ptr == ' ') ptr++;
    if (strlen(ptr) >= 2) {
        byteStr[0] = ptr[0]; byteStr[1] = ptr[1];
        A = (uint8_t)strtol(byteStr, nullptr, 16);
        ptr += 2;
    }

    // Parse byte B (if needed)
    while (*ptr == ' ') ptr++;
    if (strlen(ptr) >= 2) {
        byteStr[0] = ptr[0]; byteStr[1] = ptr[1];
        B = (uint8_t)strtol(byteStr, nullptr, 16);
    }

    // Apply OBD-II formula per PID
    switch (pid) {
        case 0x05: return (float)A - 40.0f;           // Coolant Temp °C
        case 0x0C: return ((float)(A * 256 + B)) / 4.0f; // RPM
        case 0x0D: return (float)A;                   // Speed km/h
        case 0x11: return (float)A * 100.0f / 255.0f; // Throttle %
        default:   return -1.0f;
    }
}

bool OBDClient::readAllPIDs(OBDData_t &data) {
    char resp[64];
    float val;

    // ── Coolant Temp (PID 0x05) ──────────────────────────────────────────────
    if (!sendCommand("0105\r", resp, sizeof(resp))) return false;
    val = parsePID(0x05, resp);
    if (val < -40.0f || val > 215.0f) return false;
    data.coolantTemp = val;

    // ── RPM (PID 0x0C) ───────────────────────────────────────────────────────
    if (!sendCommand("010C\r", resp, sizeof(resp))) return false;
    val = parsePID(0x0C, resp);
    if (val < 0) return false;
    data.rpm = (uint16_t)val;

    // ── Speed (PID 0x0D) ─────────────────────────────────────────────────────
    if (!sendCommand("010D\r", resp, sizeof(resp))) return false;
    val = parsePID(0x0D, resp);
    if (val < 0) return false;
    data.speed = (uint8_t)val;

    // ── Throttle (PID 0x11) ──────────────────────────────────────────────────
    if (!sendCommand("0111\r", resp, sizeof(resp))) return false;
    val = parsePID(0x11, resp);
    if (val < 0) return false;
    data.throttle = (uint8_t)val;

    data.valid     = true;
    data.timestamp = millis();
    _lastSuccessMs = millis();
    return true;
}

// ─── FreeRTOS Task ────────────────────────────────────────────────────────────
void taskOBDAcquire(void* pvParameters) {
    OBDClient obd;
    OBDData_t data;
    extern QueueHandle_t xOBDQueue;
    extern volatile SystemState_t gSystemState;

    gSystemState = STATE_CONNECTING;

    // Retry connect loop
    while (!obd.connect()) {
        Serial.println("[OBD] Retrying connection in 5s...");
        vTaskDelay(pdMS_TO_TICKS(OBD_TIMEOUT_MS));
    }
    gSystemState = STATE_MONITORING;

    TickType_t xLastWakeTime = xTaskGetTickCount();

    for (;;) {
        if (!obd.isConnected()) {
            gSystemState = STATE_ERROR_RECOVERY;
            Serial.println("[OBD] Connection lost. Reconnecting...");
            obd.disconnect();
            vTaskDelay(pdMS_TO_TICKS(2000));
            if (obd.connect()) gSystemState = STATE_MONITORING;
            continue;
        }

        memset(&data, 0, sizeof(data));
        if (obd.readAllPIDs(data)) {
            // Non-blocking send — drop oldest if queue full
            if (xQueueSend(xOBDQueue, &data, 0) != pdTRUE) {
                OBDData_t dummy;
                xQueueReceive(xOBDQueue, &dummy, 0);
                xQueueSend(xOBDQueue, &data, 0);
            }
        } else {
            // Mark stale data
            data.valid = false;
            xQueueSend(xOBDQueue, &data, 0);
        }

        vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(OBD_SAMPLE_MS));
    }
}