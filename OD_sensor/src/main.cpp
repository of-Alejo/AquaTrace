/**
 * @file main.cpp
 * @brief Emulador del sensor de Oxígeno Disuelto SEN0237-A (salida analógica por DAC).
 *
 * Programación cooperativa simple: sin tareas FreeRTOS ni mutex. El bucle
 * principal es no bloqueante y usa millis() para temporizar la simulación.
 *
 * Conexión con la boya:
 *   - GPIO25 (DAC1) del emulador  ->  pin ADC1 de la boya
 *   - GND del emulador            ->  GND de la boya (OBLIGATORIO, tierra común)
 */
#include <Arduino.h>

#include "OdEmulator.h"

namespace {

// --- Configuración de hardware ---
constexpr uint8_t k_u8PinDacOutput = 25;  // DAC1 del ESP32

// --- Configuración del puerto serial ---
constexpr uint32_t k_u32SerialBaudRate = 115200;
constexpr uint32_t k_u32SerialWaitMs = 2000;  // Espera máxima por el monitor serial

// --- Configuración de la simulación ---
constexpr uint32_t k_u32UpdateIntervalMs = 2000;  // Periodo de actualización [ms]
constexpr float k_fltWaterTempC = 25.0f;          // Debe coincidir con la T usada por la boya

// --- Estado global ---
OdEmulator g_objOdEmulator(k_u8PinDacOutput);
uint32_t g_u32LastUpdateMs = 0;

/**
 * @brief Imprime el estado actual del emulador por el puerto serial.
 */
void vPrintStatus() {
    Serial.printf("[OD] %.2f mg/L | Vout: %.0f mV | DAC: %u/255 | T: %.1f C\n",
                  g_objOdEmulator.fltGetOdMgL(),
                  g_objOdEmulator.fltGetVoltageMv(),
                  static_cast<unsigned>(g_objOdEmulator.u8GetDacValue()),
                  g_objOdEmulator.fltGetWaterTemperature());
}

}  // namespace

void setup() {
    Serial.begin(k_u32SerialBaudRate);

    // Espera acotada: no se bloquea si no hay monitor serial conectado
    const uint32_t u32StartMs = millis();
    while (!Serial && (millis() - u32StartMs) < k_u32SerialWaitMs) {
        delay(10);
    }

    Serial.println();
    Serial.println(F("[OD] Emulador SEN0237-A iniciado (sin FreeRTOS)."));

    if (!g_objOdEmulator.bBegin()) {
        Serial.println(F("[OD][ERROR] Pin DAC invalido. Use GPIO25 o GPIO26."));
        while (true) {
            delay(1000);
        }
    }

    g_objOdEmulator.vSetWaterTemperature(k_fltWaterTempC);

    g_u32LastUpdateMs = millis();
    vPrintStatus();
}

void loop() {
    // La resta sin signo es segura ante el desbordamiento de millis()
    const uint32_t u32NowMs = millis();
    if ((u32NowMs - g_u32LastUpdateMs) >= k_u32UpdateIntervalMs) {
        g_u32LastUpdateMs = u32NowMs;

        g_objOdEmulator.vUpdateSimulation();
        vPrintStatus();
    }
}