// Centraliza los pines y parámetros de configuración de AquaTrace.
#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

constexpr uint8_t ID_NODE = 1;

// ==========================================
// SENSORES ANALÓGICOS Y DIGITALES
// ==========================================

constexpr uint8_t PIN_PH = 34;
constexpr uint8_t PIN_TEMP = 4;
constexpr uint8_t PIN_DO = 35; // Dissolved Oxygen

// ==========================================
// GPS NEO-6M: UART2
// ==========================================

constexpr uint8_t PIN_GPS_RX = 25;
constexpr uint8_t PIN_GPS_TX = 26;

// ==========================================
// RTC DS1302: COMUNICACIÓN DE TRES HILOS
// ==========================================

constexpr uint8_t PIN_RTC_CLK = 21;
constexpr uint8_t PIN_RTC_DAT = 22;
constexpr uint8_t PIN_RTC_RST = 23;

// ==========================================
// TURBIDEZ: UART1
// ==========================================

constexpr uint8_t PIN_RS485_RX = 19;
constexpr uint8_t PIN_RS485_TX = 18;

// ==========================================
// VELOCIDADES SERIALES
// ==========================================

constexpr uint32_t BAUD_CONSOLE = 115200;
constexpr uint32_t BAUD_GPS = 9600;
constexpr uint32_t BAUD_MODBUS = 9600;

// ==========================================
// INTERVALOS
// ==========================================

constexpr uint32_t READ_INTERVAL_MS = 2000;
constexpr uint32_t MODBUS_TIMEOUT_MS = 350;
constexpr uint32_t MAX_GPS_AGE_MS = 5000;

// ==========================================
// SENSOR DE pH - PH-4502C
// ==========================================

constexpr uint8_t NUM_PH_SAMPLES = 20;
constexpr uint32_t PH_SAMPLE_DELAY_MS = 10;

constexpr float R1_OHM = 10000.0f;
constexpr float R2_OHM = 20000.0f;

constexpr float PH_SLOPE = -5.70f;
constexpr float PH_OFFSET = 21.34f;

// ==========================================
// SENSOR DE OXÍGENO DISUELTO
// ==========================================

constexpr uint8_t NUM_DO_SAMPLES = 20;
constexpr float DO_MAX_PPM = 20.0f;
constexpr float DO_MAX_VOLTAGE = 3.3f;

// ==========================================
// MODBUS DE TURBIDEZ
// ==========================================

constexpr uint8_t MODBUS_ID = 1;
constexpr uint16_t MODBUS_REGISTER = 0x0000;
constexpr float MODBUS_SCALE = 10.0f;

#endif // CONFIG_H