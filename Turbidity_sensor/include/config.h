#pragma once

// =====================================================================
// CONFIGURACION DEL EMULADOR SEN0710 (solo ESP32 DevKit clasico)
// =====================================================================

#include <Arduino.h>

namespace cfg {

// Valor especial: "este pin no se usa"
constexpr uint8_t U8_PIN_NONE = 0xFF;

// ---------------------------------------------------------------------
// PINES (UART2 del ESP32, conexion DIRECTA entre dos ESP32, sin RS485)
// ---------------------------------------------------------------------
// El cableado debe ir CRUZADO:
//     TX del emulador  ->  RX de la boya
//     RX del emulador  <-  TX de la boya
//     GND del emulador <->  GND de la boya   (obligatorio)
//
// Se puede usar cualquier GPIO (la UART del ESP32 es remapeable). Evitar:
//   - GPIO 6 a 11 (flash interna)         - GPIO 1 y 3 (USB / monitor serial)
//   - GPIO 0, 2, 5, 12, 15 (arranque)      - GPIO 34 a 39 como TX (son solo entrada)
// Buenas opciones: 4, 13, 14, 16, 17, 18, 19, 21, 22, 23, 26, 27, 32, 33
constexpr uint8_t U8_PIN_RS485_RX = 16;     // RX del emulador  <- TX de la boya
constexpr uint8_t U8_PIN_RS485_TX = 17;     // TX del emulador  -> RX de la boya

// Sin modulo RS485 no hay pin DE/RE. Solo cambiar si algun dia se usa un
// transceptor MAX3485/SP3485 (pin DE y RE unidos).
constexpr uint8_t U8_PIN_RS485_DE_RE = U8_PIN_NONE;

// ---------------------------------------------------------------------
// COMUNICACION
// ---------------------------------------------------------------------
constexpr uint32_t U32_BAUD_CONSOLE = 115200;

// 8N1. El SEN0710 real sale de fabrica a 4800; debe ser IGUAL al de la boya.
// Valores validos: 1200, 2400, 4800, 9600, 19200, 38400, 57600, 115200
constexpr uint32_t U32_BAUD_MODBUS = 9600;

// Imprime cada trama Modbus recibida/enviada en hexadecimal (diagnostico)
constexpr bool B_LOG_MODBUS = true;

// Periodo del resumen de estado por consola
constexpr uint32_t U32_STATUS_PERIOD_MS = 2000;

// ---------------------------------------------------------------------
// ESCLAVO MODBUS
// ---------------------------------------------------------------------
constexpr uint8_t U8_MODBUS_ID = 1;  // Direccion de fabrica del SEN0710

// Los registros guardan el valor x10 (resolucion 0.1), igual que el sensor real
constexpr float F32_REG_SCALE = 10.0f;

// Margen que se suma al silencio de fin de trama (t3.5 se calcula con el baud)
constexpr uint32_t U32_FRAME_GAP_MARGIN_US = 1000;

// Tiempo de respuesta del sensor (un sensor real tarda unos ms en contestar)
constexpr uint32_t U32_RESPONSE_DELAY_MS = 10;

// Tiempo de guarda alrededor de la conmutacion DE/RE
constexpr uint32_t U32_DE_GUARD_US = 100;

// ---------------------------------------------------------------------
// MAPA DE REGISTROS (segun la wiki oficial de DFRobot SEN0710)
// ---------------------------------------------------------------------
constexpr uint16_t U16_REG_TURBIDITY = 0x0000;         // uint16, NTU x10        (FC 03/04)
constexpr uint16_t U16_REG_TEMPERATURE = 0x0001;       // int16,  grados C x10   (FC 03/04)
constexpr uint16_t U16_REG_TURBIDITY_OFFSET = 0x0050;  // int16 x10, desviacion  (FC 03/04/06/10)
constexpr uint16_t U16_REG_TEMPERATURE_OFFSET = 0x0051;  // int16 x10, desviacion (FC 03/04/06/10)
constexpr uint16_t U16_REG_DEVICE_ADDRESS = 0x07D0;    // 1..254                 (FC 03/04/06/10)
constexpr uint16_t U16_REG_BAUD_CODE = 0x07D1;         // 0..7 (ver wiki)        (FC 03/04/06/10)
constexpr uint16_t U16_REG_CALIBRATION_1 = 0x1010;     // calibracion 2 puntos   (FC 10)
constexpr uint16_t U16_REG_CALIBRATION_2 = 0x1011;     // calibracion 2 puntos   (FC 10)

// ---------------------------------------------------------------------
// EMULACION DE LA TURBIDEZ
// ---------------------------------------------------------------------
constexpr uint32_t U32_EMU_PERIOD_MS = 100;  // cada cuanto se recalcula la medicion

constexpr float F32_NTU_MIN = 0.0f;
constexpr float F32_NTU_MAX = 1000.0f;

constexpr float F32_BASE_NTU = 8.0f;          // turbidez base del rio
constexpr float F32_DRIFT_NTU = 3.0f;         // amplitud de la deriva lenta
constexpr float F32_DRIFT_PERIOD_S = 600.0f;  // periodo de la deriva
constexpr float F32_NOISE_NTU = 0.6f;         // amplitud del ruido

// Pico de turbidez (vertimiento): se dispara con el comando 's' por consola
constexpr float F32_SPIKE_DEFAULT_NTU = 600.0f;
constexpr float F32_SPIKE_TAU_S = 45.0f;  // constante de decaimiento del pico

// ---------------------------------------------------------------------
// EMULACION DE LA TEMPERATURA (sensor integrado del SEN0710)
// ---------------------------------------------------------------------
constexpr float F32_TEMP_BASE_C = 18.0f;
constexpr float F32_TEMP_DRIFT_C = 0.8f;
constexpr float F32_TEMP_DRIFT_PERIOD_S = 1800.0f;
constexpr float F32_TEMP_NOISE_C = 0.05f;

}  // namespace cfg