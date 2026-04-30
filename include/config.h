#pragma once
#include <Arduino.h>

// ─── ELM327 Wi-Fi AP credentials (ESP32 connects TO this) ────────────────────
#define ELM327_SSID      "WiFi_OBDII"   // your ELM327's AP name
#define ELM327_PASSWORD  ""             // usually open/no password
#define OBD_HOST         "192.168.0.10" // ELM327 default gateway IP
#define OBD_PORT         35000

// ─── ESP32's own AP (laptop/phone connects TO this) ───────────────────────────
#define AP_SSID          "SmartOBD-Dashboard"
#define AP_PASSWORD      "obd12345"

// ─── Hardware Pins ────────────────────────────────────────────────────────────
#define LED_PIN          GPIO_NUM_2
#define BUZZER_PIN       GPIO_NUM_4

// ─── FreeRTOS Task Priorities (lower number = lower priority) ─────────────────
#define PRIORITY_OBD_ACQUIRE    4   // Highest — real-time data acquisition
#define PRIORITY_RULE_ENGINE    3   // Medium  — fault evaluation
#define PRIORITY_ALERT          3   // Medium  — alert handling
#define PRIORITY_WEB_PUBLISH    2   // Lower   — web dashboard publishing
#define PRIORITY_STATE_MGR      1   // Lowest  — state machine management

// ─── Task Stack Sizes ─────────────────────────────────────────────────────────
#define STACK_OBD       4096
#define STACK_RULES     3072
#define STACK_ALERT     2048
#define STACK_WEB       4096
#define STACK_STATE     2048

// ─── FreeRTOS Queue / Timing ─────────────────────────────────────────────────
#define OBD_QUEUE_SIZE          5
#define FAULT_QUEUE_SIZE        5
#define OBD_SAMPLE_MS           500   // 100 ms — OBD acquire period
#define RULE_EVAL_MS            500   // 200 ms — rule evaluation period
#define WEB_PUBLISH_MS          500   // 500 ms — WebSocket broadcast period


// ─── Timeout: only flag if NO successful read for 5 seconds ───────────────────
#define OBD_TIMEOUT_MS          5000

// ─── Fault Detection Thresholds ───────────────────────────────────────────────
#define THRESH_COOLANT_WARN     100   // °C
#define THRESH_COOLANT_CRIT     115   // °C
#define THRESH_RPM_HIGH         5000  // RPM
#define THRESH_RPM_REDLINE      6500  // RPM
#define THRESH_THROTTLE_RAPID   80    // % change in 2 seconds → aggressive accel
#define THRESH_SPEED_OVERSPEED  180   // km/h

// RPM high sustained — trigger only if above threshold for N consecutive samples
#define RPM_HIGH_SUSTAIN_COUNT  50    // 50 × 200 ms = 10 sec

// ─── System States ────────────────────────────────────────────────────────────
typedef enum {
    STATE_INIT           = 0,
    STATE_CONNECTING     = 1,
    STATE_MONITORING     = 2,
    STATE_ALERT          = 3,
    STATE_ERROR_RECOVERY = 4
} SystemState_t;

// ─── OBD Data Struct (shared across modules) ─────────────────────────────────
typedef struct {
    float    coolantTemp;    // °C
    uint16_t rpm;            // RPM
    uint8_t  speed;          // km/h
    uint8_t  throttle;       // %
    bool     valid;          // data freshness flag
    uint32_t timestamp;      // millis()
} OBDData_t;

// ─── Fault Flags Struct ───────────────────────────────────────────────────────
typedef struct {
    bool overheatWarning;     // coolant > WARN
    bool overheatCritical;    // coolant > CRIT
    bool highRPM;             // RPM > HIGH sustained
    bool redlineRPM;          // RPM > REDLINE (immediate)
    bool aggressiveAccel;     // throttle jump > 80% in 2 s
    bool overspeed;           // speed > 180 km/h
    bool obdTimeout;          // no OBD data for > 3 s
    uint8_t activeCount;      // how many faults active
} FaultFlags_t;