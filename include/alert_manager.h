#pragma once
#include "config.h"

class AlertManager {
public:
    AlertManager(gpio_num_t ledPin, gpio_num_t buzzerPin);
    void begin();
    void handle(const FaultFlags_t &faults);
    void allOff();

private:
    gpio_num_t _led;
    gpio_num_t _buzzer;
    void       beep(uint16_t freqHz, uint16_t durationMs);
};

void taskAlertManager(void* pvParameters);