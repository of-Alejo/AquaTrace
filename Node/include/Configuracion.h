
// Centraliza los pines y parámetros de configuración de AquaTrace.
#ifndef CONFIGURACION_H
#define CONFIGURACION_H

#include <Arduino.h>

constexpr uint8_t ID_BOYA = 1;

// ==========================================
// SENSORES ANALÓGICOS Y DIGITALES
// ==========================================

constexpr uint8_t PIN_PH = 34;
constexpr uint8_t PIN_TEMP = 4;
constexpr uint8_t PIN_OD = 35;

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

constexpr uint32_t BAUD_CONSOLA = 115200;
constexpr uint32_t BAUD_GPS = 9600;
constexpr uint32_t BAUD_MODBUS = 9600;

// ==========================================
// INTERVALOS
// ==========================================

constexpr uint32_t INTERVALO_LECTURA_MS = 2000;
constexpr uint32_t TIMEOUT_MODBUS_MS = 350;
constexpr uint32_t EDAD_MAXIMA_GPS_MS = 5000;

// ==========================================
// SENSOR DE pH - PH-4502C
// ==========================================

constexpr uint8_t NUM_MUESTRAS_PH = 20;
constexpr uint32_t RETARDO_MUESTRA_PH_MS = 10;

constexpr float R1_OHM = 10000.0f;
constexpr float R2_OHM = 20000.0f;

constexpr float PH_SLOPE = -5.70f;
constexpr float PH_OFFSET = 21.34f;

// ==========================================
// SENSOR DE OXÍGENO DISUELTO
// ==========================================

constexpr uint8_t NUM_MUESTRAS_OD = 20;
constexpr float OD_MAX_PPM = 20.0f;
constexpr float OD_VOLTAJE_MAX = 3.3f;

// ==========================================
// MODBUS DE TURBIDEZ
// ==========================================

constexpr uint8_t MODBUS_ID = 1;
constexpr uint16_t MODBUS_REGISTRO = 0x0000;
constexpr float MODBUS_ESCALA = 10.0f;

#endif
