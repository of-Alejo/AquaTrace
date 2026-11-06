// Implementa la comunicación UART directa y lectura de turbidez mediante Modbus RTU.

#include <Arduino.h>
#include <math.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "Config.h"
#include "TurbiditySensor.h"
#include "GpsSensor.h"

// ==========================================
// COMUNICACIÓN UART1
// ==========================================

static HardwareSerial g_rs485Serial(1);

// ==========================================
// CALCULAR CRC16 MODBUS
// ==========================================

static uint16_t u16CalculateCrc16(const uint8_t *pu8Data, size_t xLength) {
    uint16_t u16Crc = 0xFFFF;

    for (size_t xIndex = 0; xIndex < xLength; xIndex++) {
        u16Crc ^= pu8Data[xIndex];

        for (uint8_t u8Bit = 0; u8Bit < 8; u8Bit++) {
            if (u16Crc & 0x0001) {
                u16Crc = (u16Crc >> 1) ^ 0xA001;
            } else {
                u16Crc >>= 1;
            }
        }
    }

    return u16Crc;
}

// ==========================================
// INICIALIZAR TURBIDEZ
// ==========================================

void vInitTurbidity() {
    // UART directa
    g_rs485Serial.begin(
        BAUD_MODBUS,
        SERIAL_8N1,
        PIN_RS485_RX,
        PIN_RS485_TX
    );
}

// ==========================================
// LEER TURBIDEZ MEDIANTE MODBUS RTU
// ==========================================

bool bReadTurbidity(float &fNtu) {
    fNtu = NAN;

    // --------------------------------------
    // CONSTRUIR SOLICITUD MODBUS
    // --------------------------------------
    uint8_t arr_u8Request[8] = {
        MODBUS_ID,
        0x03,
        static_cast<uint8_t>(MODBUS_REGISTER >> 8),
        static_cast<uint8_t>(MODBUS_REGISTER & 0xFF),
        0x00,
        0x01,
        0x00,
        0x00
    };

    const uint16_t u16RequestCrc = u16CalculateCrc16(arr_u8Request, 6);
    arr_u8Request[6] = static_cast<uint8_t>(u16RequestCrc & 0xFF);
    arr_u8Request[7] = static_cast<uint8_t>(u16RequestCrc >> 8);

    // --------------------------------------
    // LIMPIAR BUFFER ANTERIOR
    // --------------------------------------
    while (g_rs485Serial.available() > 0) {
        g_rs485Serial.read();
    }

    // --------------------------------------
    // ENVIAR SOLICITUD POR UART
    // --------------------------------------
    g_rs485Serial.write(arr_u8Request, sizeof(arr_u8Request));
    g_rs485Serial.flush();

    // --------------------------------------
    // RECIBIR RESPUESTA
    // --------------------------------------
    uint8_t arr_u8Response[7] = {};
    size_t xReceived = 0;
    const uint32_t u32StartMs = millis();

    while (
        xReceived < sizeof(arr_u8Response) &&
        (millis() - u32StartMs) < MODBUS_TIMEOUT_MS
    ) {
        // Mantener activa la recepción GPS
        vProcessGps();

        while (
            g_rs485Serial.available() > 0 &&
            xReceived < sizeof(arr_u8Response)
        ) {
            arr_u8Response[xReceived++] = static_cast<uint8_t>(g_rs485Serial.read());
        }

        vTaskDelay(pdMS_TO_TICKS(1));
    }

    // --------------------------------------
    // VERIFICAR LONGITUD
    // --------------------------------------
    if (xReceived != sizeof(arr_u8Response)) {
        return false;
    }

    // --------------------------------------
    // VERIFICAR IDENTIFICADOR Y FUNCIÓN
    // --------------------------------------
    if (
        arr_u8Response[0] != MODBUS_ID ||
        arr_u8Response[1] != 0x03 ||
        arr_u8Response[2] != 0x02
    ) {
        return false;
    }

    // --------------------------------------
    // VERIFICAR CRC
    // --------------------------------------
    const uint16_t u16ReceivedCrc =
        static_cast<uint16_t>(arr_u8Response[5]) |
        (static_cast<uint16_t>(arr_u8Response[6]) << 8);

    const uint16_t u16ExpectedCrc = u16CalculateCrc16(arr_u8Response, 5);

    if (u16ReceivedCrc != u16ExpectedCrc) {
        return false;
    }

    // --------------------------------------
    // RECONSTRUIR REGISTRO Y CONVERTIR A NTU
    // --------------------------------------
    const uint16_t u16Register =
        (static_cast<uint16_t>(arr_u8Response[3]) << 8) |
        static_cast<uint16_t>(arr_u8Response[4]);

    fNtu = static_cast<float>(u16Register) / MODBUS_SCALE;

    return true;
}