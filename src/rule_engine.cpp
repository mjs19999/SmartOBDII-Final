#include "rule_engine.h"
#include "globals.h"

RuleEngine::RuleEngine()
    : _rpmHighCount(0), _prevThrottle(0), _throttleTimestamp(0) {}

void RuleEngine::evaluate(const OBDData_t &data, FaultFlags_t &faults) {
    memset(&faults, 0, sizeof(faults));

    if (!data.valid) {
        faults.obdTimeout = (millis() - data.timestamp > 3000);
        return;
    }

    // ── Rule 1: Coolant Overheat Warning ─────────────────────────────────────
    faults.overheatWarning  = (data.coolantTemp >= THRESH_COOLANT_WARN);

    // ── Rule 2: Coolant Critical ──────────────────────────────────────────────
    faults.overheatCritical = (data.coolantTemp >= THRESH_COOLANT_CRIT);

    // ── Rule 3: High RPM (sustained 10 seconds) ───────────────────────────────
    if (data.rpm >= THRESH_RPM_HIGH) {
        _rpmHighCount++;
    } else {
        _rpmHighCount = 0; // reset if RPM drops below threshold
    }
    faults.highRPM = (_rpmHighCount >= RPM_HIGH_SUSTAIN_COUNT);

    // ── Rule 4: Redline RPM (immediate) ──────────────────────────────────────
    faults.redlineRPM = (data.rpm >= THRESH_RPM_REDLINE);

    // ── Rule 5: Aggressive Acceleration (throttle +80% in 2 seconds) ─────────
    uint32_t elapsed = data.timestamp - _throttleTimestamp;
    if (elapsed >= 2000) {
        float delta = (float)data.throttle - _prevThrottle;
        faults.aggressiveAccel = (delta >= THRESH_THROTTLE_RAPID);
        _prevThrottle      = data.throttle;
        _throttleTimestamp = data.timestamp;
    }

    // ── Rule 6: Overspeed ─────────────────────────────────────────────────────
    faults.overspeed = (data.speed >= THRESH_SPEED_OVERSPEED);

    // ── Rule 7: Correlation — Overheat + High RPM ────────────────────────────
    // (Both rules 1 & 3 firing together elevates severity; handled in alert_manager)

    // Count active faults
    faults.activeCount = faults.overheatWarning + faults.overheatCritical +
                         faults.highRPM + faults.redlineRPM +
                         faults.aggressiveAccel + faults.overspeed +
                         faults.obdTimeout;
}

void taskRuleEngine(void* pvParameters) {
    RuleEngine    engine;
    OBDData_t     data;
    FaultFlags_t  faults;
    extern volatile SystemState_t gSystemState;

    TickType_t xLastWakeTime = xTaskGetTickCount();

    for (;;) {
        // Consume the freshest OBD reading (peek, not blocking wait)
        while (xQueueReceive(xOBDQueue, &data, 0) == pdTRUE) {
            // drain to latest
        }

        engine.evaluate(data, faults);

        portENTER_CRITICAL(&gDataMux);
        memcpy((void*)&gLatestOBD,    &data,   sizeof(OBDData_t));
        memcpy((void*)&gLatestFaults, &faults, sizeof(FaultFlags_t));
        portEXIT_CRITICAL(&gDataMux);

        // Push to alert queue
        if (faults.activeCount > 0) {
            if (gSystemState == STATE_MONITORING)
                gSystemState = STATE_ALERT;
            xQueueSend(xFaultQueue, &faults, 0);
        } else {
            if (gSystemState == STATE_ALERT)
                gSystemState = STATE_MONITORING;
        }

        vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(RULE_EVAL_MS));
    }
}