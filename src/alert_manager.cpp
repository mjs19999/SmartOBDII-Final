#include "alert_manager.h"
#include "driver/ledc.h"
#include "globals.h"

AlertManager::AlertManager(gpio_num_t ledPin, gpio_num_t buzzerPin)
    : _led(ledPin), _buzzer(buzzerPin) {}

void AlertManager::begin() {
    gpio_set_direction(_led,    GPIO_MODE_OUTPUT);
    gpio_set_direction(_buzzer, GPIO_MODE_OUTPUT);

    // Setup LEDC for buzzer PWM (channel 0, timer 0)
    ledc_timer_config_t timer = {
        .speed_mode      = LEDC_LOW_SPEED_MODE,
        .duty_resolution = LEDC_TIMER_10_BIT,
        .timer_num       = LEDC_TIMER_0,
        .freq_hz         = 2000,
        .clk_cfg         = LEDC_AUTO_CLK
    };
    ledc_timer_config(&timer);

    ledc_channel_config_t channel = {
        .gpio_num   = _buzzer,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel    = LEDC_CHANNEL_0,
        .timer_sel  = LEDC_TIMER_0,
        .duty       = 0,
        .hpoint     = 0
    };
    ledc_channel_config(&channel);
}

void AlertManager::beep(uint16_t freqHz, uint16_t durationMs) {
    ledc_set_freq(LEDC_LOW_SPEED_MODE, LEDC_TIMER_0, freqHz);
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, 512); // 50% duty
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
    vTaskDelay(pdMS_TO_TICKS(durationMs));
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, 0);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
}

void AlertManager::allOff() {
    gpio_set_level(_led, 0);
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, 0);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
}

void AlertManager::handle(const FaultFlags_t &faults) {
    allOff();

    if (faults.overheatCritical || faults.redlineRPM) {
        // CRITICAL — rapid LED blink + continuous high-pitch beep
        gpio_set_level(_led, 1);
        beep(3000, 200);
        gpio_set_level(_led, 0);
        vTaskDelay(pdMS_TO_TICKS(100));
        gpio_set_level(_led, 1);
        beep(3000, 200);
        gpio_set_level(_led, 0);

    } else if (faults.overheatWarning || faults.highRPM || faults.overspeed) {
        // WARNING — single LED flash + single beep
        gpio_set_level(_led, 1);
        beep(2000, 300);
        gpio_set_level(_led, 0);

    } else if (faults.aggressiveAccel) {
        // ADVISORY — LED only
        gpio_set_level(_led, 1);
        vTaskDelay(pdMS_TO_TICKS(200));
        gpio_set_level(_led, 0);

    } else if (faults.obdTimeout) {
        // CONNECTION LOST — slow blink, no beep
        gpio_set_level(_led, 1);
        vTaskDelay(pdMS_TO_TICKS(500));
        gpio_set_level(_led, 0);
    }
}

void taskAlertManager(void* pvParameters) {
    AlertManager alerts(LED_PIN, BUZZER_PIN);
    alerts.begin();
    FaultFlags_t faults;

    for (;;) {
        // Block until a fault is enqueued (max 1 second wait)
        if (xQueueReceive(xFaultQueue, &faults, pdMS_TO_TICKS(1000)) == pdTRUE) {
            alerts.handle(faults);
        } else {
            alerts.allOff(); // no fault → ensure outputs are cleared
        }
    }
}