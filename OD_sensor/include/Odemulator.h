/**
 * @file OdEmulator.h
 * @brief Emulador del sensor de Oxígeno Disuelto DFRobot Gravity SEN0237-A.
 *
 * Genera una concentración de OD simulada (caminata aleatoria acotada) y la
 * convierte al voltaje analógico exacto que entregaría el sensor real. El
 * modelo usa la calibración de un punto de la referencia oficial de DFRobot:
 *
 *     V_sat(T) = V_cal + 35 mV/°C * (T - T_cal)
 *     OD(µg/L) = V(mV) * OD_sat(T) / V_sat(T)
 *
 * Aquí se aplica la fórmula inversa (OD -> voltaje), de modo que el firmware
 * de la boya, usando la fórmula directa, recupere el mismo valor de OD.
 *
 * El voltaje se emite por el DAC de 8 bits del ESP32 (GPIO25 o GPIO26).
 *
 * Hardware objetivo: ESP32 clásico. El ESP32-S3 (Heltec V3) no tiene DAC.
 */
#ifndef OD_EMULATOR_H
#define OD_EMULATOR_H

#include <Arduino.h>

#if !defined(CONFIG_IDF_TARGET_ESP32)
#error "OdEmulator requiere un ESP32 clasico con DAC (GPIO25/GPIO26). El ESP32-S3 no tiene DAC."
#endif

class OdEmulator {
public:
    /**
     * @brief Constructor. No accede al hardware (seguro para objetos globales).
     * @param u8DacPin Pin de salida del DAC (25 o 26).
     */
    explicit OdEmulator(uint8_t u8DacPin);

    /**
     * @brief Inicializa el generador aleatorio y escribe el valor inicial en el DAC.
     * @return true si el pin es válido; false en caso contrario.
     */
    bool bBegin();

    /**
     * @brief Avanza un paso la simulación y actualiza la salida del DAC.
     *        Es no bloqueante; el llamador decide la periodicidad.
     */
    void vUpdateSimulation();

    /**
     * @brief Define la temperatura del agua usada para la compensación.
     *        Debe coincidir con la temperatura que usa la boya (DS18B20).
     * @param fltWaterTempC Temperatura en °C (se acota a 0..40 °C).
     */
    void vSetWaterTemperature(float fltWaterTempC);

    /**
     * @brief Fuerza un valor de OD (útil para probar alertas de la boya).
     * @param fltOdMgL Concentración en mg/L (se acota al rango representable).
     */
    void vSetOdMgL(float fltOdMgL);

    float fltGetOdMgL() const;          ///< OD simulado [mg/L]
    float fltGetVoltageMv() const;      ///< Voltaje objetivo del sensor [mV]
    float fltGetWaterTemperature() const; ///< Temperatura de compensación [°C]
    uint8_t u8GetDacValue() const;      ///< Valor crudo escrito en el DAC (0-255)

private:
    uint8_t u8GetTempIndex() const;
    float fltGetSaturationOdMgL() const;
    float fltGetSaturationVoltageMv() const;
    float fltGetMaxOdMgL() const;
    void vApplyOutput();

    const uint8_t m_u8DacPin;   ///< Pin del DAC
    bool m_bReady;              ///< true después de bBegin() exitoso
    float m_fltWaterTempC;      ///< Temperatura de compensación [°C]
    float m_fltCurrentOdMgL;    ///< OD simulado actual [mg/L]
    float m_fltVoltageMv;       ///< Voltaje objetivo [mV]
    uint8_t m_u8DacValue;       ///< Valor del DAC (0-255)
};

#endif  // OD_EMULATOR_H