/**
 * @file OdSensor.h
 * @brief Lectura del sensor de Oxígeno Disuelto DFRobot SEN0237-A (o su emulador)
 *        desde el nodo boya (Heltec WiFi LoRa 32 V3, ESP32-S3).
 *
 * Módulo sin dependencias de FreeRTOS: puede llamarse desde la tarea de
 * sensores existente. Aplica la fórmula directa de DFRobot con compensación
 * por temperatura:
 *
 *     V_sat(T) = V_cal + 35 mV/°C * (T - T_cal)
 *     OD(µg/L) = V(mV) * OD_sat(T) / V_sat(T)
 *
 * IMPORTANTE: la tabla y las constantes deben ser idénticas a las del emulador.
 */
#ifndef OD_SENSOR_H
#define OD_SENSOR_H

#include <Arduino.h>

class OdSensor {
public:
    /**
     * @brief Constructor. No accede al hardware.
     * @param u8AdcPin Pin ADC1 conectado a la salida del sensor/emulador.
     *        Evitar ADC2 (conflicto con WiFi) y los pines usados por LoRa/OLED.
     */
    explicit OdSensor(uint8_t u8AdcPin);

    /**
     * @brief Configura el ADC (resolución 12 bits, atenuación 11 dB).
     */
    void vBegin();

    /**
     * @brief Lee el sensor y calcula el OD compensado por temperatura.
     * @param fltWaterTempC Temperatura del agua [°C] (p. ej. del DS18B20), válida en 0..40.
     * @param fltOdMgL      [salida] Concentración de OD [mg/L].
     * @return true si la lectura es válida; false si la temperatura o el voltaje
     *         están fuera de rango (en ese caso fltOdMgL no se modifica).
     */
    bool bReadOd(float fltWaterTempC, float &fltOdMgL);

    /**
     * @brief Último voltaje leído en el pin [mV] (útil para depuración).
     */
    float fltGetVoltageMv() const;

private:
    float fltReadAveragedMilliVolts() const;

    const uint8_t m_u8AdcPin;  ///< Pin ADC1 de entrada
    float m_fltVoltageMv;      ///< Último voltaje promediado [mV]
};

#endif  // OD_SENSOR_H