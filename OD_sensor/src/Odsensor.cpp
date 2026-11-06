/**
 * @file OdSensor.cpp
 * @brief Implementación de la lectura del sensor SEN0237-A en la boya.
 */
#include "OdSensor.h"

#include <cmath>

namespace {

// ---------------------------------------------------------------------------
// Modelo del sensor (debe coincidir con OdEmulator.cpp)
// ---------------------------------------------------------------------------
constexpr float k_fltCalVoltageMv = 1600.0f;        // Voltaje en saturación a T de calibración [mV]
constexpr int16_t k_i16CalTempC = 25;               // Temperatura de calibración [°C]
constexpr float k_fltVoltageSlopeMvPerC = 35.0f;    // Compensación térmica [mV/°C]

constexpr float k_fltMinTempC = 0.0f;               // Límites de la tabla de saturación
constexpr float k_fltMaxTempC = 40.0f;

// Solubilidad del oxígeno en agua dulce [µg/L] para 0..40 °C (índice = °C).
const uint16_t k_arr_u16SaturationOdUgL[41] = {
    14460, 14220, 13820, 13440, 13090, 12740, 12420, 12110, 11810, 11530,
    11260, 11010, 10770, 10530, 10300, 10080,  9860,  9660,  9460,  9270,
     9080,  8900,  8730,  8570,  8410,  8250,  8110,  7960,  7820,  7690,
     7560,  7430,  7300,  7180,  7070,  6950,  6840,  6730,  6630,  6530,
     6410};

// ---------------------------------------------------------------------------
// ADC
// ---------------------------------------------------------------------------
constexpr uint8_t k_u8AdcResolutionBits = 12;
constexpr uint8_t k_u8SampleCount = 16;             // Muestras promediadas por lectura
constexpr uint32_t k_u32SampleGapUs = 200;          // Pausa entre muestras [µs]
constexpr float k_fltAdcMaxValidMv = 3100.0f;       // Techo útil del ADC1 a 11 dB (ESP32-S3)

}  // namespace

OdSensor::OdSensor(uint8_t u8AdcPin)
    : m_u8AdcPin(u8AdcPin),
      m_fltVoltageMv(0.0f) {
}

void OdSensor::vBegin() {
    pinMode(m_u8AdcPin, INPUT);
    analogReadResolution(k_u8AdcResolutionBits);
    analogSetPinAttenuation(m_u8AdcPin, ADC_11db);
}

float OdSensor::fltReadAveragedMilliVolts() const {
    uint32_t u32SumMv = 0;
    for (uint8_t u8Index = 0; u8Index < k_u8SampleCount; ++u8Index) {
        // analogReadMilliVolts aplica la calibración de fábrica del ADC
        u32SumMv += analogReadMilliVolts(m_u8AdcPin);
        delayMicroseconds(k_u32SampleGapUs);
    }
    return static_cast<float>(u32SumMv) / static_cast<float>(k_u8SampleCount);
}

bool OdSensor::bReadOd(float fltWaterTempC, float &fltOdMgL) {
    // Una temperatura inválida (p. ej. -127 del DS18B20 desconectado) invalida la lectura
    if (std::isnan(fltWaterTempC) || fltWaterTempC < k_fltMinTempC || fltWaterTempC > k_fltMaxTempC) {
        return false;
    }

    m_fltVoltageMv = fltReadAveragedMilliVolts();
    if (m_fltVoltageMv > k_fltAdcMaxValidMv) {
        return false;  // ADC saturado
    }

    // Truncamiento a entero, igual que la referencia de DFRobot
    const uint8_t u8TempIndex = static_cast<uint8_t>(fltWaterTempC);
    const int16_t i16TempDelta = static_cast<int16_t>(u8TempIndex) - k_i16CalTempC;
    const float fltSaturationVoltageMv =
        k_fltCalVoltageMv + k_fltVoltageSlopeMvPerC * static_cast<float>(i16TempDelta);

    const float fltOdUgL =
        m_fltVoltageMv * static_cast<float>(k_arr_u16SaturationOdUgL[u8TempIndex]) / fltSaturationVoltageMv;

    fltOdMgL = fltOdUgL / 1000.0f;
    return true;
}

float OdSensor::fltGetVoltageMv() const {
    return m_fltVoltageMv;
}