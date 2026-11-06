/**
 * @file OdEmulator.cpp
 * @brief Implementación del emulador del sensor SEN0237-A.
 */
#include "OdEmulator.h"

#include <cmath>
#include <esp_random.h>

namespace {

// ---------------------------------------------------------------------------
// Modelo del sensor SEN0237-A (calibración de un punto, valores por defecto
// de la referencia de DFRobot). Ajustar si el sensor real se calibró distinto.
// ---------------------------------------------------------------------------
constexpr float k_fltCalVoltageMv = 1600.0f;        // Voltaje en saturación a T de calibración [mV]
constexpr int16_t k_i16CalTempC = 25;               // Temperatura de calibración [°C]
constexpr float k_fltVoltageSlopeMvPerC = 35.0f;    // Compensación térmica [mV/°C]
constexpr float k_fltSensorMaxVoltageMv = 3000.0f;  // Salida máxima del sensor [mV]
constexpr float k_fltSensorMaxOdMgL = 20.0f;        // Rango máximo del sensor [mg/L]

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
// DAC del ESP32
// ---------------------------------------------------------------------------
constexpr float k_fltDacFullScaleMv = 3300.0f;  // Salida a 255; medir con multímetro y ajustar
constexpr float k_fltDacMaxValue = 255.0f;
constexpr uint8_t k_u8DacPin1 = 25;
constexpr uint8_t k_u8DacPin2 = 26;

// ---------------------------------------------------------------------------
// Simulación
// ---------------------------------------------------------------------------
constexpr float k_fltInitialOdMgL = 7.5f;           // Valor inicial estable [mg/L]
constexpr float k_fltDefaultWaterTempC = 25.0f;     // Temperatura de compensación por defecto
constexpr int32_t k_i32MaxStepCentiMgL = 10;        // Paso aleatorio máximo: ±0.10 mg/L

/**
 * @brief Acota un valor al intervalo [fltMin, fltMax].
 */
float fltClamp(float fltValue, float fltMin, float fltMax) {
    if (fltValue < fltMin) {
        return fltMin;
    }
    if (fltValue > fltMax) {
        return fltMax;
    }
    return fltValue;
}

}  // namespace

OdEmulator::OdEmulator(uint8_t u8DacPin)
    : m_u8DacPin(u8DacPin),
      m_bReady(false),
      m_fltWaterTempC(k_fltDefaultWaterTempC),
      m_fltCurrentOdMgL(k_fltInitialOdMgL),
      m_fltVoltageMv(0.0f),
      m_u8DacValue(0) {
}

bool OdEmulator::bBegin() {
    if (m_u8DacPin != k_u8DacPin1 && m_u8DacPin != k_u8DacPin2) {
        return false;
    }

    // Semilla con el generador por hardware (no depende de un pin ADC flotante)
    randomSeed(esp_random());

    m_bReady = true;
    vApplyOutput();  // Salida válida desde el primer instante
    return true;
}

void OdEmulator::vUpdateSimulation() {
    // Caminata aleatoria suave que emula la variación natural del agua
    const float fltDelta =
        static_cast<float>(random(-k_i32MaxStepCentiMgL, k_i32MaxStepCentiMgL + 1)) / 100.0f;
    m_fltCurrentOdMgL += fltDelta;
    vApplyOutput();
}

void OdEmulator::vSetWaterTemperature(float fltWaterTempC) {
    if (std::isnan(fltWaterTempC)) {
        return;
    }
    m_fltWaterTempC = fltClamp(fltWaterTempC, k_fltMinTempC, k_fltMaxTempC);
    vApplyOutput();
}

void OdEmulator::vSetOdMgL(float fltOdMgL) {
    if (std::isnan(fltOdMgL)) {
        return;
    }
    m_fltCurrentOdMgL = fltOdMgL;
    vApplyOutput();
}

float OdEmulator::fltGetOdMgL() const {
    return m_fltCurrentOdMgL;
}

float OdEmulator::fltGetVoltageMv() const {
    return m_fltVoltageMv;
}

float OdEmulator::fltGetWaterTemperature() const {
    return m_fltWaterTempC;
}

uint8_t OdEmulator::u8GetDacValue() const {
    return m_u8DacValue;
}

uint8_t OdEmulator::u8GetTempIndex() const {
    // Truncamiento a entero, igual que la referencia de DFRobot
    return static_cast<uint8_t>(fltClamp(m_fltWaterTempC, k_fltMinTempC, k_fltMaxTempC));
}

float OdEmulator::fltGetSaturationOdMgL() const {
    return static_cast<float>(k_arr_u16SaturationOdUgL[u8GetTempIndex()]) / 1000.0f;
}

float OdEmulator::fltGetSaturationVoltageMv() const {
    const int16_t i16TempDelta = static_cast<int16_t>(u8GetTempIndex()) - k_i16CalTempC;
    return k_fltCalVoltageMv + k_fltVoltageSlopeMvPerC * static_cast<float>(i16TempDelta);
}

float OdEmulator::fltGetMaxOdMgL() const {
    // Mayor OD que se puede representar sin superar la salida máxima del sensor
    const float fltOdAtMaxVoltage =
        k_fltSensorMaxVoltageMv * fltGetSaturationOdMgL() / fltGetSaturationVoltageMv();
    return (fltOdAtMaxVoltage < k_fltSensorMaxOdMgL) ? fltOdAtMaxVoltage : k_fltSensorMaxOdMgL;
}

void OdEmulator::vApplyOutput() {
    // 1. Acotar el OD al rango físico/representable
    m_fltCurrentOdMgL = fltClamp(m_fltCurrentOdMgL, 0.0f, fltGetMaxOdMgL());

    // 2. OD -> voltaje del sensor (fórmula inversa de DFRobot)
    m_fltVoltageMv = fltClamp(
        m_fltCurrentOdMgL * fltGetSaturationVoltageMv() / fltGetSaturationOdMgL(),
        0.0f,
        k_fltSensorMaxVoltageMv);

    // 3. Voltaje -> código del DAC (0-255)
    const float fltDacCode =
        fltClamp((m_fltVoltageMv / k_fltDacFullScaleMv) * k_fltDacMaxValue, 0.0f, k_fltDacMaxValue);
    m_u8DacValue = static_cast<uint8_t>(lroundf(fltDacCode));

    // 4. Escribir en el pin solo si el emulador fue inicializado
    if (m_bReady) {
        dacWrite(m_u8DacPin, m_u8DacValue);
    }
}