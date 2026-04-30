#pragma once
#include "config.h"

class RuleEngine {
public:
    RuleEngine();
    void evaluate(const OBDData_t &data, FaultFlags_t &faults);

private:
    uint16_t _rpmHighCount;      // sustained-high RPM counter
    float    _prevThrottle;      // for rapid-acceleration detection
    uint32_t _throttleTimestamp; // millis of last throttle snapshot
};

void taskRuleEngine(void* pvParameters);