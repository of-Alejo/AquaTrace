// Implementa la lectura ADC y la conversión estimada de oxígeno disuelto mediante FreeRTOS.

#include <Arduino.h>
#include <math.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "Config.h"
#include "ODSensor.h"

// ==========================================
// INICIALIZAR SENSOR DE OXÍGENO DISUELTO
// ==========================================

void vInitOxygen() {
    // Configurar pin como entrada analógica
    pinMode(PIN_DO, INPUT);

    // Atenuación de 11 dB (rango útil 0 - 3.3V)
    analogSetPinAttenuation(PIN_DO, ADC_11db);
}

// ==========================================
// LEER OXÍGENO DISUELTO (PPM)
// ==========================================

float fReadOxygenPpm() {
    uint32_t u32SumMilliVolts = 0;

    for (uint8_t u8Index = 0; u8Index < NUM_DO_SAMPLES; u8Index++) {
        // Leer voltaje calibrado por el ADC del ESP32
        u32SumMilliVolts += analogReadMilliVolts(PIN_DO);

        // Espera no bloqueante de FreeRTOS para ceder la CPU
        vTaskDelay(pdMS_TO_TICKS(3));
    }

    // Calcular voltaje promedio en voltios
    const float fVoltage =
        (static_cast<float>(u32SumMilliVolts) / NUM_DO_SAMPLES) / 1000.0f;

    // Verificar rango de voltaje válido
    if (!isfinite(fVoltage) || fVoltage < 0.0f || fVoltage > DO_MAX_VOLTAGE) {
        return NAN;
    }

    // Calcular concentración estimada en PPM
    return (fVoltage / DO_MAX_VOLTAGE) * DO_MAX_PPM;
}