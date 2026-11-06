/**
 * @file turbidity_emulator.cpp
 * @brief Implementación del emulador del sensor de turbidez SEN0710 (esclavo Modbus-RTU).
 */
#include "turbidity_emulator.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <esp_random.h>

#include "modbus_crc.h"

namespace {

// ---------------------------------------------------------------------------
// Constantes del protocolo Modbus RTU
// ---------------------------------------------------------------------------
constexpr uint8_t k_u8FcReadHolding = 0x03;
constexpr uint8_t k_u8FcReadInput = 0x04;
constexpr uint8_t k_u8FcWriteSingle = 0x06;
constexpr uint8_t k_u8FcWriteMultiple = 0x10;

constexpr uint8_t k_u8ExIllegalFunction = 0x01;
constexpr uint8_t k_u8ExIllegalAddress = 0x02;
constexpr uint8_t k_u8ExIllegalValue = 0x03;

constexpr uint16_t k_u16MaxReadRegisters = 125;
constexpr uint16_t k_u16MaxWriteRegisters = 123;
constexpr size_t k_szMinFrameLen = 4;  // ID + FC + CRC(2)
constexpr size_t k_szMaxLogBytes = 32;

// Código del registro 0x07D1 -> baudios (según la wiki del SEN0710)
constexpr uint8_t k_u8BaudTableSize = 8;
const uint32_t k_arr_u32BaudTable[k_u8BaudTableSize] = {2400, 4800, 9600, 19200, 38400, 57600, 115200, 1200};
constexpr uint16_t k_u16InvalidBaudCode = 0xFFFF;

constexpr float k_fltTwoPi = 6.28318530718f;
constexpr float k_fltSpikeFloorNtu = 0.05f;  // por debajo se considera pico terminado

// ---------------------------------------------------------------------------
// Utilidades
// ---------------------------------------------------------------------------
float fltClamp(float fltValue, float fltMin, float fltMax) {
    if (fltValue < fltMin) {
        return fltMin;
    }
    if (fltValue > fltMax) {
        return fltMax;
    }
    return fltValue;
}

int32_t i32Clamp(int32_t i32Value, int32_t i32Min, int32_t i32Max) {
    if (i32Value < i32Min) {
        return i32Min;
    }
    if (i32Value > i32Max) {
        return i32Max;
    }
    return i32Value;
}

/** @brief Lee un entero de 16 bits big-endian (el byte alto va primero en Modbus). */
uint16_t u16ReadBe(const uint8_t *pu8Data) {
    return static_cast<uint16_t>((static_cast<uint16_t>(pu8Data[0]) << 8) | pu8Data[1]);
}

/** @brief Escribe un entero de 16 bits big-endian. */
void vWriteBe(uint8_t *pu8Data, uint16_t u16Value) {
    pu8Data[0] = static_cast<uint8_t>(u16Value >> 8);
    pu8Data[1] = static_cast<uint8_t>(u16Value & 0xFF);
}

uint16_t u16BaudToCode(uint32_t u32Baud) {
    for (uint8_t u8Index = 0; u8Index < k_u8BaudTableSize; u8Index++) {
        if (k_arr_u32BaudTable[u8Index] == u32Baud) {
            return u8Index;
        }
    }
    return k_u16InvalidBaudCode;
}

/** @brief Fase [0, 2π) de una señal periódica, sin pérdida de precisión en float. */
float fltPhaseRad(uint32_t u32NowMs, float fltPeriodS) {
    const uint32_t u32PeriodMs = static_cast<uint32_t>(fltPeriodS * 1000.0f);
    if (u32PeriodMs == 0) {
        return 0.0f;
    }
    return k_fltTwoPi * static_cast<float>(u32NowMs % u32PeriodMs) / static_cast<float>(u32PeriodMs);
}

/** @brief Ruido de distribución triangular (aprox. gaussiana) en [-fltAmplitude, +fltAmplitude]. */
float fltRandomSymmetric(float fltAmplitude) {
    const long lSum = random(-1000, 1001) + random(-1000, 1001);
    return (static_cast<float>(lSum) / 2000.0f) * fltAmplitude;
}

}  // namespace

// ===========================================================================
// Construcción e inicialización
// ===========================================================================
TurbidityEmulator::TurbidityEmulator(uint8_t u8RxPin, uint8_t u8TxPin, uint8_t u8DeRePin, uint8_t u8SlaveId)
    : m_u8RxPin(u8RxPin),
      m_u8TxPin(u8TxPin),
      m_u8DeRePin(u8DeRePin),
      m_u8SlaveId(u8SlaveId),
      m_u32Baud(cfg::U32_BAUD_MODBUS),
      m_u32FrameGapUs(0),
      m_bVerbose(cfg::B_LOG_MODBUS),
      m_au8RxBuf(),
      m_szRxLen(0),
      m_bRxOverflow(false),
      m_u32LastRxUs(0),
      m_au8TxBuf(),
      m_szTxLen(0),
      m_bTxPending(false),
      m_u32TxDueUs(0),
      m_bBroadcast(false),
      m_stStats(),
      m_u16TurbidityOffsetRaw(0),
      m_u16TemperatureOffsetRaw(0),
      m_u16BaudCode(0),
      m_fltTurbidityNtu(cfg::F32_BASE_NTU),
      m_fltTemperatureC(cfg::F32_TEMP_BASE_C),
      m_u32LastEmuMs(0),
      m_fltSpikePeakNtu(0.0f),
      m_u32SpikeStartMs(0) {
}

bool TurbidityEmulator::bBegin() {
    m_u32Baud = cfg::U32_BAUD_MODBUS;
    m_u16BaudCode = u16BaudToCode(m_u32Baud);
    if (m_u16BaudCode == k_u16InvalidBaudCode) {
        return false;  // Baudios no soportados por el SEN0710
    }

    // Silencio de fin de trama t3.5 (Modbus RTU): 3.5 caracteres de 11 bits.
    // Para baudios > 19200 la norma fija 1750 us.
    const uint32_t u32T35Us = (m_u32Baud > 19200UL) ? 1750UL : (38500000UL / m_u32Baud);
    m_u32FrameGapUs = u32T35Us + cfg::U32_FRAME_GAP_MARGIN_US;

    // DE/RE en reposo = LOW (escucha). Solo si hay modulo RS485.
    if (m_u8DeRePin != cfg::U8_PIN_NONE) {
        pinMode(m_u8DeRePin, OUTPUT);
        digitalWrite(m_u8DeRePin, LOW);
    }

    Serial2.begin(m_u32Baud, SERIAL_8N1, m_u8RxPin, m_u8TxPin);
    randomSeed(esp_random());

    m_szRxLen = 0;
    m_bRxOverflow = false;
    m_bTxPending = false;

    // Medición válida desde el primer instante
    const uint32_t u32NowMs = millis();
    vSampleEmulation(u32NowMs);
    m_u32LastEmuMs = u32NowMs;
    return true;
}

// ===========================================================================
// Emulación física
// ===========================================================================
void TurbidityEmulator::vUpdateEmulation() {
    const uint32_t u32NowMs = millis();
    if ((u32NowMs - m_u32LastEmuMs) < cfg::U32_EMU_PERIOD_MS) {
        return;
    }
    m_u32LastEmuMs = u32NowMs;
    vSampleEmulation(u32NowMs);
}

void TurbidityEmulator::vSampleEmulation(uint32_t u32NowMs) {
    // Turbidez = base + deriva lenta senoidal + ruido + pico de vertimiento
    const float fltTurbidity = cfg::F32_BASE_NTU +
                               cfg::F32_DRIFT_NTU * sinf(fltPhaseRad(u32NowMs, cfg::F32_DRIFT_PERIOD_S)) +
                               fltRandomSymmetric(cfg::F32_NOISE_NTU) +
                               fltGetSpikeNtu(u32NowMs);
    m_fltTurbidityNtu = fltClamp(fltTurbidity, cfg::F32_NTU_MIN, cfg::F32_NTU_MAX);

    // Temperatura = base + deriva lenta + ruido pequeño
    m_fltTemperatureC = cfg::F32_TEMP_BASE_C +
                        cfg::F32_TEMP_DRIFT_C * sinf(fltPhaseRad(u32NowMs, cfg::F32_TEMP_DRIFT_PERIOD_S)) +
                        fltRandomSymmetric(cfg::F32_TEMP_NOISE_C);
}

float TurbidityEmulator::fltGetSpikeNtu(uint32_t u32NowMs) const {
    if (m_fltSpikePeakNtu <= 0.0f) {
        return 0.0f;
    }
    const float fltElapsedS = static_cast<float>(u32NowMs - m_u32SpikeStartMs) / 1000.0f;
    const float fltValue = m_fltSpikePeakNtu * expf(-fltElapsedS / cfg::F32_SPIKE_TAU_S);
    return (fltValue < k_fltSpikeFloorNtu) ? 0.0f : fltValue;
}

void TurbidityEmulator::vTriggerSpike(float fltPeakNtu) {
    if (fltPeakNtu <= 0.0f) {
        return;
    }
    const uint32_t u32NowMs = millis();
    // Si ya había un pico en curso, el nuevo se suma a lo que queda de él
    m_fltSpikePeakNtu = fltGetSpikeNtu(u32NowMs) + fltPeakNtu;
    m_u32SpikeStartMs = u32NowMs;
    vSampleEmulation(u32NowMs);
}

// ===========================================================================
// Valores visibles para el maestro (incluyen las desviaciones configuradas)
// ===========================================================================
uint16_t TurbidityEmulator::u16GetTurbidityRegister() const {
    const int32_t i32Raw = static_cast<int32_t>(lroundf(m_fltTurbidityNtu * cfg::F32_REG_SCALE)) +
                           static_cast<int16_t>(m_u16TurbidityOffsetRaw);
    const int32_t i32Max = static_cast<int32_t>(lroundf(cfg::F32_NTU_MAX * cfg::F32_REG_SCALE));
    return static_cast<uint16_t>(i32Clamp(i32Raw, 0, i32Max));
}

int16_t TurbidityEmulator::i16GetTemperatureRegister() const {
    const int32_t i32Raw = static_cast<int32_t>(lroundf(m_fltTemperatureC * cfg::F32_REG_SCALE)) +
                           static_cast<int16_t>(m_u16TemperatureOffsetRaw);
    return static_cast<int16_t>(i32Clamp(i32Raw, -32768, 32767));
}

float TurbidityEmulator::fltGetTurbidityNtu() const {
    return static_cast<float>(u16GetTurbidityRegister()) / cfg::F32_REG_SCALE;
}

float TurbidityEmulator::fltGetTemperatureC() const {
    return static_cast<float>(i16GetTemperatureRegister()) / cfg::F32_REG_SCALE;
}

uint8_t TurbidityEmulator::u8GetSlaveId() const {
    return m_u8SlaveId;
}

uint32_t TurbidityEmulator::u32GetBaud() const {
    return m_u32Baud;
}

const ModbusStats &TurbidityEmulator::stGetStats() const {
    return m_stStats;
}

void TurbidityEmulator::vSetVerbose(bool bVerbose) {
    m_bVerbose = bVerbose;
}

bool TurbidityEmulator::bIsVerbose() const {
    return m_bVerbose;
}

// ===========================================================================
// Bucle Modbus (no bloqueante)
// ===========================================================================
void TurbidityEmulator::vProcessModbus() {
    vReceiveBytes();

    // Fin de trama = silencio de bus >= t3.5 (norma Modbus RTU)
    if (m_szRxLen > 0 && (micros() - m_u32LastRxUs) >= m_u32FrameGapUs) {
        vHandleFrame();
    }

    vTransmitIfDue();
}

void TurbidityEmulator::vReceiveBytes() {
    while (Serial2.available() > 0) {
        const int iByte = Serial2.read();
        if (iByte < 0) {
            break;
        }
        ++m_stStats.u32BytesRx;

        if (m_szRxLen < sizeof(m_au8RxBuf)) {
            m_au8RxBuf[m_szRxLen++] = static_cast<uint8_t>(iByte);
        } else {
            m_bRxOverflow = true;
        }
        m_u32LastRxUs = micros();
    }
}

void TurbidityEmulator::vHandleFrame() {
    ++m_stStats.u32FramesRx;
    vLogFrame("RX", m_au8RxBuf, m_szRxLen);

    vDispatchFrame();

    // Buffer libre para la siguiente petición
    m_szRxLen = 0;
    m_bRxOverflow = false;
}

void TurbidityEmulator::vDispatchFrame() {
    if (m_bRxOverflow || m_szRxLen < k_szMinFrameLen) {
        ++m_stStats.u32ShortFrames;
        if (m_bVerbose) {
            Serial.println(F("[MODBUS] Trama descartada: demasiado corta o larga."));
        }
        return;
    }

    // 1. Verificación de integridad (CRC en orden bajo-alto)
    const uint16_t u16CrcRx = static_cast<uint16_t>(m_au8RxBuf[m_szRxLen - 2]) |
                              (static_cast<uint16_t>(m_au8RxBuf[m_szRxLen - 1]) << 8);
    const uint16_t u16CrcCalc = crc16Modbus(m_au8RxBuf, m_szRxLen - 2);
    if (u16CrcRx != u16CrcCalc) {
        ++m_stStats.u32CrcErrors;
        if (m_bVerbose) {
            Serial.printf("[MODBUS] CRC invalido (recibido %04X, esperado %04X). Revisar baudios/formato.\n",
                          u16CrcRx, u16CrcCalc);
        }
        return;
    }

    // 2. Dirección: la nuestra o difusión (0). Otra dirección se ignora en silencio.
    const uint8_t u8Id = m_au8RxBuf[0];
    m_bBroadcast = (u8Id == 0);
    if (!m_bBroadcast && u8Id != m_u8SlaveId) {
        ++m_stStats.u32OtherId;
        if (m_bVerbose) {
            Serial.printf("[MODBUS] Peticion para ID %u; el emulador es ID %u. Se ignora.\n",
                          static_cast<unsigned>(u8Id), static_cast<unsigned>(m_u8SlaveId));
        }
        return;
    }

    // 3. Función solicitada
    const uint8_t u8Function = m_au8RxBuf[1];
    switch (u8Function) {
        case k_u8FcReadHolding:
        case k_u8FcReadInput:
            vHandleRead(u8Function);
            break;
        case k_u8FcWriteSingle:
            vHandleWriteSingle();
            break;
        case k_u8FcWriteMultiple:
            vHandleWriteMultiple();
            break;
        default:
            vQueueException(u8Function, k_u8ExIllegalFunction);
            break;
    }
}

// ===========================================================================
// Funciones Modbus
// ===========================================================================
bool TurbidityEmulator::bReadRegister(uint16_t u16Address, uint16_t &u16Value) const {
    switch (u16Address) {
        case cfg::U16_REG_TURBIDITY:
            u16Value = u16GetTurbidityRegister();
            return true;
        case cfg::U16_REG_TEMPERATURE:
            u16Value = static_cast<uint16_t>(i16GetTemperatureRegister());
            return true;
        case cfg::U16_REG_TURBIDITY_OFFSET:
            u16Value = m_u16TurbidityOffsetRaw;
            return true;
        case cfg::U16_REG_TEMPERATURE_OFFSET:
            u16Value = m_u16TemperatureOffsetRaw;
            return true;
        case cfg::U16_REG_DEVICE_ADDRESS:
            u16Value = m_u8SlaveId;
            return true;
        case cfg::U16_REG_BAUD_CODE:
            u16Value = m_u16BaudCode;
            return true;
        default:
            return false;  // Registro inexistente
    }
}

void TurbidityEmulator::vHandleRead(uint8_t u8Function) {
    // Petición: ID(1) FC(1) DIR(2) CANT(2) CRC(2) = 8 bytes
    if (m_szRxLen != 8) {
        vQueueException(u8Function, k_u8ExIllegalValue);
        return;
    }

    const uint16_t u16Start = u16ReadBe(&m_au8RxBuf[2]);
    const uint16_t u16Quantity = u16ReadBe(&m_au8RxBuf[4]);

    if (u16Quantity < 1 || u16Quantity > k_u16MaxReadRegisters) {
        vQueueException(u8Function, k_u8ExIllegalValue);
        return;
    }
    if (static_cast<uint32_t>(u16Start) + u16Quantity - 1 > 0xFFFFUL) {
        vQueueException(u8Function, k_u8ExIllegalAddress);
        return;
    }

    // Respuesta: ID FC BYTES [DATOS...] CRC. Todos los registros pedidos deben existir.
    m_au8TxBuf[0] = m_au8RxBuf[0];
    m_au8TxBuf[1] = u8Function;
    m_au8TxBuf[2] = static_cast<uint8_t>(u16Quantity * 2);

    for (uint16_t u16Index = 0; u16Index < u16Quantity; u16Index++) {
        uint16_t u16Value = 0;
        if (!bReadRegister(static_cast<uint16_t>(u16Start + u16Index), u16Value)) {
            vQueueException(u8Function, k_u8ExIllegalAddress);
            return;
        }
        vWriteBe(&m_au8TxBuf[3 + (u16Index * 2)], u16Value);
    }

    ++m_stStats.u32RequestsOk;
    vQueueFrame(3 + (static_cast<size_t>(u16Quantity) * 2));
}

uint8_t TurbidityEmulator::u8ValidateWrite(uint8_t u8Function, uint16_t u16Address, uint16_t u16Value) const {
    switch (u16Address) {
        case cfg::U16_REG_TURBIDITY_OFFSET:
        case cfg::U16_REG_TEMPERATURE_OFFSET:
            return 0;
        case cfg::U16_REG_DEVICE_ADDRESS:
            return (u16Value >= 1 && u16Value <= 254) ? 0 : k_u8ExIllegalValue;
        case cfg::U16_REG_BAUD_CODE:
            return (u16Value < k_u8BaudTableSize) ? 0 : k_u8ExIllegalValue;
        case cfg::U16_REG_CALIBRATION_1:
        case cfg::U16_REG_CALIBRATION_2:
            // Según la wiki, la calibración solo se acepta con FC 0x10
            return (u8Function == k_u8FcWriteMultiple) ? 0 : k_u8ExIllegalAddress;
        default:
            return k_u8ExIllegalAddress;  // Solo lectura o inexistente
    }
}

void TurbidityEmulator::vApplyWrite(uint16_t u16Address, uint16_t u16Value) {
    switch (u16Address) {
        case cfg::U16_REG_TURBIDITY_OFFSET:
            m_u16TurbidityOffsetRaw = u16Value;
            Serial.printf("[TURBIDEZ] Desviacion de turbidez = %d (x10)\n", static_cast<int>(static_cast<int16_t>(u16Value)));
            break;
        case cfg::U16_REG_TEMPERATURE_OFFSET:
            m_u16TemperatureOffsetRaw = u16Value;
            Serial.printf("[TURBIDEZ] Desviacion de temperatura = %d (x10)\n", static_cast<int>(static_cast<int16_t>(u16Value)));
            break;
        case cfg::U16_REG_DEVICE_ADDRESS:
            m_u8SlaveId = static_cast<uint8_t>(u16Value);
            Serial.printf("[TURBIDEZ] Nueva direccion Modbus = %u\n", static_cast<unsigned>(u16Value));
            break;
        case cfg::U16_REG_BAUD_CODE:
            // Se guarda el código, pero el emulador sigue a la velocidad de cfg::U32_BAUD_MODBUS
            m_u16BaudCode = u16Value;
            Serial.printf("[TURBIDEZ] Codigo de baudios = %u (el emulador mantiene %lu hasta reiniciar)\n",
                          static_cast<unsigned>(u16Value), static_cast<unsigned long>(m_u32Baud));
            break;
        case cfg::U16_REG_CALIBRATION_1:
        case cfg::U16_REG_CALIBRATION_2:
            Serial.printf("[TURBIDEZ] Calibracion recibida (reg 0x%04X = %u). Sin efecto en el emulador.\n",
                          static_cast<unsigned>(u16Address), static_cast<unsigned>(u16Value));
            break;
        default:
            break;
    }
}

void TurbidityEmulator::vHandleWriteSingle() {
    // Petición: ID FC DIR(2) VALOR(2) CRC(2) = 8 bytes
    if (m_szRxLen != 8) {
        vQueueException(k_u8FcWriteSingle, k_u8ExIllegalValue);
        return;
    }

    const uint16_t u16Address = u16ReadBe(&m_au8RxBuf[2]);
    const uint16_t u16Value = u16ReadBe(&m_au8RxBuf[4]);

    const uint8_t u8Error = u8ValidateWrite(k_u8FcWriteSingle, u16Address, u16Value);
    if (u8Error != 0) {
        vQueueException(k_u8FcWriteSingle, u8Error);
        return;
    }

    vApplyWrite(u16Address, u16Value);

    // La respuesta de FC 0x06 es un eco de la petición
    memcpy(m_au8TxBuf, m_au8RxBuf, 6);
    ++m_stStats.u32RequestsOk;
    vQueueFrame(6);
}

void TurbidityEmulator::vHandleWriteMultiple() {
    // Petición: ID FC DIR(2) CANT(2) BYTES(1) DATOS(2*CANT) CRC(2)
    if (m_szRxLen < 9) {
        vQueueException(k_u8FcWriteMultiple, k_u8ExIllegalValue);
        return;
    }

    const uint16_t u16Start = u16ReadBe(&m_au8RxBuf[2]);
    const uint16_t u16Quantity = u16ReadBe(&m_au8RxBuf[4]);
    const uint8_t u8ByteCount = m_au8RxBuf[6];

    if (u16Quantity < 1 || u16Quantity > k_u16MaxWriteRegisters ||
        u8ByteCount != (u16Quantity * 2) || m_szRxLen != static_cast<size_t>(9 + u8ByteCount)) {
        vQueueException(k_u8FcWriteMultiple, k_u8ExIllegalValue);
        return;
    }
    if (static_cast<uint32_t>(u16Start) + u16Quantity - 1 > 0xFFFFUL) {
        vQueueException(k_u8FcWriteMultiple, k_u8ExIllegalAddress);
        return;
    }

    // Primero se valida todo, luego se aplica (escritura atómica)
    for (uint16_t u16Index = 0; u16Index < u16Quantity; u16Index++) {
        const uint16_t u16Value = u16ReadBe(&m_au8RxBuf[7 + (u16Index * 2)]);
        const uint8_t u8Error =
            u8ValidateWrite(k_u8FcWriteMultiple, static_cast<uint16_t>(u16Start + u16Index), u16Value);
        if (u8Error != 0) {
            vQueueException(k_u8FcWriteMultiple, u8Error);
            return;
        }
    }
    for (uint16_t u16Index = 0; u16Index < u16Quantity; u16Index++) {
        vApplyWrite(static_cast<uint16_t>(u16Start + u16Index), u16ReadBe(&m_au8RxBuf[7 + (u16Index * 2)]));
    }

    // Respuesta: ID FC DIR(2) CANT(2) CRC
    memcpy(m_au8TxBuf, m_au8RxBuf, 6);
    ++m_stStats.u32RequestsOk;
    vQueueFrame(6);
}

// ===========================================================================
// Transmisión
// ===========================================================================
void TurbidityEmulator::vQueueException(uint8_t u8Function, uint8_t u8Code) {
    ++m_stStats.u32Exceptions;
    if (m_bVerbose) {
        Serial.printf("[MODBUS] Excepcion 0x%02X para la funcion 0x%02X\n",
                      static_cast<unsigned>(u8Code), static_cast<unsigned>(u8Function));
    }
    m_au8TxBuf[0] = m_au8RxBuf[0];
    m_au8TxBuf[1] = static_cast<uint8_t>(u8Function | 0x80);
    m_au8TxBuf[2] = u8Code;
    vQueueFrame(3);
}

void TurbidityEmulator::vQueueFrame(size_t szLenWithoutCrc) {
    // Las peticiones de difusión (ID 0) nunca se responden
    if (m_bBroadcast) {
        return;
    }

    const uint16_t u16Crc = crc16Modbus(m_au8TxBuf, szLenWithoutCrc);
    m_au8TxBuf[szLenWithoutCrc] = static_cast<uint8_t>(u16Crc & 0xFF);  // CRC: byte bajo primero
    m_au8TxBuf[szLenWithoutCrc + 1] = static_cast<uint8_t>(u16Crc >> 8);
    m_szTxLen = szLenWithoutCrc + 2;

    // La respuesta sale tras el retardo configurado, sin bloquear el loop
    m_u32TxDueUs = micros() + (cfg::U32_RESPONSE_DELAY_MS * 1000UL);
    m_bTxPending = true;
}

void TurbidityEmulator::vTransmitIfDue() {
    if (!m_bTxPending) {
        return;
    }
    // Comparación segura ante el desbordamiento de micros()
    if (static_cast<int32_t>(micros() - m_u32TxDueUs) < 0) {
        return;
    }
    vTransmit();
    m_bTxPending = false;
}

void TurbidityEmulator::vTransmit() {
    // Activar transmisión del transceptor RS485 (si existe)
    if (m_u8DeRePin != cfg::U8_PIN_NONE) {
        digitalWrite(m_u8DeRePin, HIGH);
        delayMicroseconds(cfg::U32_DE_GUARD_US);
    }

    Serial2.write(m_au8TxBuf, m_szTxLen);
    Serial2.flush();  // Espera a que el último bit salga físicamente

    // Volver a escucha
    if (m_u8DeRePin != cfg::U8_PIN_NONE) {
        delayMicroseconds(cfg::U32_DE_GUARD_US);
        digitalWrite(m_u8DeRePin, LOW);
    }

    // Descartar cualquier eco/residuo recibido durante la transmisión
    while (Serial2.available() > 0) {
        Serial2.read();
    }
    m_szRxLen = 0;
    m_bRxOverflow = false;

    vLogFrame("TX", m_au8TxBuf, m_szTxLen);
}

void TurbidityEmulator::vLogFrame(const char *pcLabel, const uint8_t *pu8Data, size_t szLen) const {
    if (!m_bVerbose) {
        return;
    }

    char acLine[(3 * k_szMaxLogBytes) + 1];
    size_t szPos = 0;
    const size_t szShown = (szLen < k_szMaxLogBytes) ? szLen : k_szMaxLogBytes;
    for (size_t szIndex = 0; szIndex < szShown; szIndex++) {
        szPos += snprintf(&acLine[szPos], sizeof(acLine) - szPos, "%02X ", pu8Data[szIndex]);
    }
    acLine[szPos] = '\0';

    Serial.printf("[MODBUS] %s (%u bytes): %s%s\n", pcLabel, static_cast<unsigned>(szLen), acLine,
                  (szLen > szShown) ? "..." : "");
}