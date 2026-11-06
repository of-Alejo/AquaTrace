
// Implementa la lectura ADC calibrada y el cálculo del pH del PH-4502C.

#include <Arduino.h>
#include <math.h>

#include "Configuracion.h"
#include "SensorPH.h"

// ==========================================
// INICIALIZAR SENSOR DE pH
// ==========================================

void iniciarPH() {

    // Configurar GPIO34 como entrada analógica.
    pinMode(PIN_PH, INPUT);

    // Resolución ADC de 12 bits.
    analogReadResolution(12);

    // Atenuación de 11 dB.
    analogSetPinAttenuation(PIN_PH, ADC_11db);
}


// ==========================================
// LEER PROMEDIO ADC
// ==========================================

static float leerVoltajeGPIO34() {

    uint32_t sumaMilivoltios = 0;

    for (uint8_t i = 0; i < NUM_MUESTRAS_PH; i++) {

        // Leer voltaje calibrado por el ADC de Arduino-ESP32.
        sumaMilivoltios += analogReadMilliVolts(PIN_PH);

        delay(RETARDO_MUESTRA_PH_MS);
    }

    // Calcular promedio en milivoltios.
    const float promedioMilivoltios =
        static_cast<float>(sumaMilivoltios) / NUM_MUESTRAS_PH;

    // Convertir a voltios.
    return promedioMilivoltios / 1000.0f;
}


// ==========================================
// CALCULAR pH
// ==========================================

float leerPH() {

    // Obtener voltaje promedio medido en GPIO34.
    const float voltajeGPIO34 = leerVoltajeGPIO34();

    // Verificar lectura válida.
    if (!isfinite(voltajeGPIO34) || voltajeGPIO34 < 0.0f) {
        return NAN;
    }

    // Aplicar ecuación de calibración.
    const float ph =
        (PH_SLOPE * voltajeGPIO34) + PH_OFFSET;

    // Evitar resultados numéricamente inválidos.
    if (!isfinite(ph)) {
        return NAN;
    }

    return ph;
}
