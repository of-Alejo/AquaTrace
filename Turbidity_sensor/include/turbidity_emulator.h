/**
 * @file turbidity_emulator.h
 * @brief Emulador del sensor de turbidez DFRobot SEN0710 (esclavo Modbus-RTU / RS485).
 *
 * Reproduce el comportamiento del sensor real según la wiki oficial:
 *   - Registro 0x0000: turbidez  [NTU x10, uint16]
 *   - Registro 0x0001: temperatura [°C x10, int16]
 *   - Lectura con FC 0x03 y 0x04 de 1 o más registros (la boya normalmente
 *     pide 2 registros a la vez: turbidez + temperatura).
 *   - Escritura FC 0x06 / 0x10 de desviaciones (0x0050/0x0051), dirección
 *     (0x07D0), baudios (0x07D1) y calibración (0x1010/0x1011, solo se confirma).
 *   - Respuestas de excepción Modbus (función/dirección/valor ilegal).
 *
 * Funcionamiento cooperativo, sin FreeRTOS: llamar a vProcessModbus() y
 * vUpdateEmulation() en cada vuelta de loop().
 */
#ifndef TURBIDITY_EMULATOR_H
#define TURBIDITY_EMULATOR_H

#include <Arduino.h>

#include "config.h"

/**
 * @brief Contadores de diagnóstico del bus Modbus.
 *
 * Ayudan a distinguir el tipo de falla:
 *   - u32BytesRx == 0          -> no llega nada (cableado, pines, DE/RE).
 *   - u32CrcErrors crece       -> llegan bytes corruptos (baudios/formato distintos).
 *   - u32OtherId crece         -> la boya consulta otro ID de esclavo.
 *   - u32RequestsOk crece      -> el emulador responde bien (revisar el lado de la boya).
 */
struct ModbusStats {
    uint32_t u32BytesRx;
    uint32_t u32FramesRx;
    uint32_t u32RequestsOk;
    uint32_t u32Exceptions;
    uint32_t u32CrcErrors;
    uint32_t u32OtherId;
    uint32_t u32ShortFrames;
};

class TurbidityEmulator {
public:
    /**
     * @param u8RxPin   Pin RX de UART2 (RO del módulo RS485).
     * @param u8TxPin   Pin TX de UART2 (DI del módulo RS485).
     * @param u8DeRePin Pin DE/RE unidos, o cfg::U8_PIN_NONE si no hay RS485.
     * @param u8SlaveId Dirección Modbus inicial (1 de fábrica).
     */
    TurbidityEmulator(uint8_t u8RxPin = cfg::U8_PIN_RS485_RX,
                      uint8_t u8TxPin = cfg::U8_PIN_RS485_TX,
                      uint8_t u8DeRePin = cfg::U8_PIN_RS485_DE_RE,
                      uint8_t u8SlaveId = cfg::U8_MODBUS_ID);

    /** @brief Abre UART2, configura DE/RE y genera la primera medición. */
    bool bBegin();

    /** @brief Atiende el bus Modbus (no bloqueante). Llamar en cada loop(). */
    void vProcessModbus();

    /** @brief Recalcula la medición emulada cada cfg::U32_EMU_PERIOD_MS. */
    void vUpdateEmulation();

    /** @brief Dispara un pico de turbidez que decae exponencialmente (vertimiento). */
    void vTriggerSpike(float fltPeakNtu = cfg::F32_SPIKE_DEFAULT_NTU);

    void vSetVerbose(bool bVerbose);
    bool bIsVerbose() const;

    float fltGetTurbidityNtu() const;        ///< Valor que ve el maestro (incluye desviación)
    float fltGetTemperatureC() const;        ///< Temperatura que ve el maestro
    uint16_t u16GetTurbidityRegister() const;   ///< Registro 0x0000
    int16_t i16GetTemperatureRegister() const;  ///< Registro 0x0001
    uint8_t u8GetSlaveId() const;
    uint32_t u32GetBaud() const;
    const ModbusStats &stGetStats() const;

private:
    // --- Recepción / tramado ---
    void vReceiveBytes();
    void vHandleFrame();
    void vDispatchFrame();

    // --- Funciones Modbus ---
    void vHandleRead(uint8_t u8Function);
    void vHandleWriteSingle();
    void vHandleWriteMultiple();
    bool bReadRegister(uint16_t u16Address, uint16_t &u16Value) const;
    uint8_t u8ValidateWrite(uint8_t u8Function, uint16_t u16Address, uint16_t u16Value) const;
    void vApplyWrite(uint16_t u16Address, uint16_t u16Value);

    // --- Transmisión ---
    void vQueueFrame(size_t szLenWithoutCrc);
    void vQueueException(uint8_t u8Function, uint8_t u8Code);
    void vTransmitIfDue();
    void vTransmit();
    void vLogFrame(const char *pcLabel, const uint8_t *pu8Data, size_t szLen) const;

    // --- Emulación física ---
    void vSampleEmulation(uint32_t u32NowMs);
    float fltGetSpikeNtu(uint32_t u32NowMs) const;

    // --- Configuración ---
    const uint8_t m_u8RxPin;
    const uint8_t m_u8TxPin;
    const uint8_t m_u8DeRePin;
    uint8_t m_u8SlaveId;
    uint32_t m_u32Baud;
    uint32_t m_u32FrameGapUs;
    bool m_bVerbose;

    // --- Estado Modbus ---
    uint8_t m_au8RxBuf[256];
    size_t m_szRxLen;
    bool m_bRxOverflow;
    uint32_t m_u32LastRxUs;

    uint8_t m_au8TxBuf[256];
    size_t m_szTxLen;
    bool m_bTxPending;
    uint32_t m_u32TxDueUs;
    bool m_bBroadcast;

    ModbusStats m_stStats;

    // --- Registros configurables ---
    uint16_t m_u16TurbidityOffsetRaw;
    uint16_t m_u16TemperatureOffsetRaw;
    uint16_t m_u16BaudCode;

    // --- Estado de la emulación ---
    float m_fltTurbidityNtu;
    float m_fltTemperatureC;
    uint32_t m_u32LastEmuMs;
    float m_fltSpikePeakNtu;
    uint32_t m_u32SpikeStartMs;
};

#endif  // TURBIDITY_EMULATOR_H