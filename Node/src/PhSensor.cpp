// Implementa la lectura ADC calibrada y el cálculo del pH del PH-4502C mediante FreeRTOS.

#include <Arduino.h>
#include <math.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "Config.h"
#include "PhSensor.h"

// ==========================================
// INICIALIZAR SENSOR DE pH
// ==========================================

void vInitPh() {
    // Configurar pin como entrada analógica
    pinMode(PIN_PH, INPUT);

    // Resolución ADC de 12 bits
    analogReadResolution(12);

    // Atenuación de 11 dB (rango útil 0 - 3.3V)
    analogSetPinAttenuation(PIN_PH, ADC_11db);
}

// ==========================================
// LEER PROMEDIO ADC
// ==========================================

static float fGetGpioVoltage() {
    uint32_t u32SumMilliVolts = 0;

    for (uint8_t u8Index = 0; u8Index < NUM_PH_SAMPLES; u8Index++) {
        // Leer voltaje calibrado por el ADC del ESP32
        u32SumMilliVolts += analogReadMilliVolts(PIN_PH);

        // Espera no bloqueante de FreeRTOS para ceder la CPU
        vTaskDelay(pdMS_TO_TICKS(PH_SAMPLE_DELAY_MS));
    }

    // Calcular promedio en milivoltios
    const float fAverageMilliVolts =
        static_cast<float>(u32SumMilliVolts) / NUM_PH_SAMPLES;

    // Convertir a voltios
    return fAverageMilliVolts / 1000.0f;
}

// ==========================================
// CALCULAR pH
// ==========================================

float fReadPh() {
    // Obtener voltaje promedio medido en el pin analógico
    const float fGpioVoltage = fGetGpioVoltage();

    // Verificar lectura válida
    if (!isfinite(fGpioVoltage) || fGpioVoltage < 0.0f) {
        return NAN;
    }

    // Aplicar ecuación de calibración lineal
    const float fPh = (PH_SLOPE * fGpioVoltage) + PH_OFFSET;

    // Evitar resultados numéricamente inválidos
    if (!isfinite(fPh)) {
        return NAN;
    }

    return fPh;
}