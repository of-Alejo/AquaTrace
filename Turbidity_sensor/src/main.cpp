/**
 * @file main.cpp
 * @brief Programa principal del Emulador de Turbidez SEN0710 (esclavo Modbus-RTU, sin FreeRTOS).
 *
 * Conexión con la boya (UART directa, cableado CRUZADO):
 *   TX del emulador (GPIO17) -> RX de la boya
 *   RX del emulador (GPIO16) <- TX de la boya
 *   GND del emulador         <-> GND de la boya
 *
 * Comandos por el monitor serial:
 *   s -> dispara un pico de turbidez (vertimiento)
 *   l -> activa/desactiva el log de tramas Modbus
 *   h -> ayuda
 */
#include <Arduino.h>

#include "config.h"
#include "turbidity_emulator.h"

namespace {

constexpr uint32_t k_u32SerialWaitMs = 2000;   // Espera máxima por el monitor serial
constexpr uint8_t k_u8HintEveryNStatus = 5;    // Los avisos se repiten cada N resúmenes

TurbidityEmulator g_objTurbidityEmulator;
uint32_t g_u32LastStatusMs = 0;
uint8_t g_u8StatusCount = 0;

/**
 * @brief Imprime el resumen de estado y, si hace falta, una pista de diagnóstico.
 */
void vPrintStatus() {
    const ModbusStats &stStats = g_objTurbidityEmulator.stGetStats();

    Serial.printf("[TURBIDEZ] %.1f NTU (reg0=%u) | %.1f C (reg1=%d) | Modbus: bytes=%lu OK=%lu EXC=%lu CRC=%lu otroID=%lu\n",
                  g_objTurbidityEmulator.fltGetTurbidityNtu(),
                  static_cast<unsigned>(g_objTurbidityEmulator.u16GetTurbidityRegister()),
                  g_objTurbidityEmulator.fltGetTemperatureC(),
                  static_cast<int>(g_objTurbidityEmulator.i16GetTemperatureRegister()),
                  static_cast<unsigned long>(stStats.u32BytesRx),
                  static_cast<unsigned long>(stStats.u32RequestsOk),
                  static_cast<unsigned long>(stStats.u32Exceptions),
                  static_cast<unsigned long>(stStats.u32CrcErrors),
                  static_cast<unsigned long>(stStats.u32OtherId));

    // Pistas de diagnóstico (se repiten cada pocos resúmenes para no saturar la consola)
    ++g_u8StatusCount;
    if ((g_u8StatusCount % k_u8HintEveryNStatus) != 1) {
        return;
    }
    if (stStats.u32BytesRx == 0) {
        Serial.println(F("[TURBIDEZ] Aviso: no llega NINGUN byte. Revisar GND comun, A/B (o TX/RX cruzados) y DE/RE."));
    } else if (stStats.u32RequestsOk == 0 && stStats.u32CrcErrors > 0) {
        Serial.println(F("[TURBIDEZ] Aviso: llegan bytes pero con CRC invalido. Revisar baudios (8N1) iguales en la boya."));
    } else if (stStats.u32RequestsOk == 0 && stStats.u32OtherId > 0) {
        Serial.println(F("[TURBIDEZ] Aviso: la boya consulta otro ID de esclavo. Revisar cfg::U8_MODBUS_ID."));
    }
}

void vPrintHelp() {
    Serial.println(F("[TURBIDEZ] Comandos: s = pico de turbidez | l = log Modbus on/off | h = ayuda"));
}

/**
 * @brief Atiende los comandos de una letra recibidos por USB.
 */
void vHandleConsoleCommands() {
    while (Serial.available() > 0) {
        const char chCommand = static_cast<char>(Serial.read());
        switch (chCommand) {
            case 's':
            case 'S':
                g_objTurbidityEmulator.vTriggerSpike();
                Serial.printf("[TURBIDEZ] Pico de turbidez disparado (+%.0f NTU).\n", cfg::F32_SPIKE_DEFAULT_NTU);
                break;
            case 'l':
            case 'L':
                g_objTurbidityEmulator.vSetVerbose(!g_objTurbidityEmulator.bIsVerbose());
                Serial.printf("[TURBIDEZ] Log Modbus %s.\n", g_objTurbidityEmulator.bIsVerbose() ? "ACTIVADO" : "DESACTIVADO");
                break;
            case 'h':
            case 'H':
                vPrintHelp();
                break;
            default:
                break;  // Se ignoran saltos de línea y otros caracteres
        }
    }
}

}  // namespace

void setup() {
    Serial.begin(cfg::U32_BAUD_CONSOLE);

    // Espera acotada: no se bloquea si no hay monitor serial conectado
    const uint32_t u32StartMs = millis();
    while (!Serial && (millis() - u32StartMs) < k_u32SerialWaitMs) {
        delay(10);
    }

    Serial.println();
    Serial.println(F("[TURBIDEZ] Emulador SEN0710 iniciado (Modbus-RTU, sin FreeRTOS)."));

    if (!g_objTurbidityEmulator.bBegin()) {
        Serial.println(F("[TURBIDEZ][ERROR] Baudios no soportados por el SEN0710. Revisar cfg::U32_BAUD_MODBUS."));
        while (true) {
            delay(1000);
        }
    }

    char acDeRe[32];
    if (cfg::U8_PIN_RS485_DE_RE == cfg::U8_PIN_NONE) {
        snprintf(acDeRe, sizeof(acDeRe), "no usado (UART directa)");
    } else {
        snprintf(acDeRe, sizeof(acDeRe), "GPIO%u (RS485)", static_cast<unsigned>(cfg::U8_PIN_RS485_DE_RE));
    }
    Serial.printf("[TURBIDEZ] ID=%u | %lu baud 8N1 | RX=GPIO%u TX=GPIO%u | DE/RE=%s\n",
                  static_cast<unsigned>(g_objTurbidityEmulator.u8GetSlaveId()),
                  static_cast<unsigned long>(g_objTurbidityEmulator.u32GetBaud()),
                  static_cast<unsigned>(cfg::U8_PIN_RS485_RX),
                  static_cast<unsigned>(cfg::U8_PIN_RS485_TX),
                  acDeRe);
    vPrintHelp();

    g_u32LastStatusMs = millis();
    vPrintStatus();
}

void loop() {
    // 1. Atender el bus Modbus en cada vuelta (no bloqueante)
    g_objTurbidityEmulator.vProcessModbus();

    // 2. Avanzar la emulación física
    g_objTurbidityEmulator.vUpdateEmulation();

    // 3. Comandos de consola
    vHandleConsoleCommands();

    // 4. Resumen periódico
    const uint32_t u32NowMs = millis();
    if ((u32NowMs - g_u32LastStatusMs) >= cfg::U32_STATUS_PERIOD_MS) {
        g_u32LastStatusMs = u32NowMs;
        vPrintStatus();
    }
}