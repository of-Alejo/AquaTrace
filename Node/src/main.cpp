// Coordina las mediciones de AquaTrace y solicita su transmisión mediante FreeRTOS sin bloquear el sistema.

#include <Arduino.h>
#include <math.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "Config.h"
#include "Measurement.h"

#include "PhSensor.h"
#include "TemperatureSensor.h"
#include "ODSensor.h"
#include "TurbiditySensor.h"
#include "GpsSensor.h"
#include "RtcSensor.h"
#include "Transmission.h"
#include "Storage.h"

// ==========================================
// VARIABLE GLOBAL DE MEDICIÓN
// ==========================================

static Measurement g_stMeasurement;

// ==========================================
// IMPRIMIR VALOR NUMÉRICO O NULL
// ==========================================

static void vPrintValue(const char* pcName, float fValue) {
    Serial.print(pcName);
    Serial.print(":");

    if (isfinite(fValue)) {
        Serial.println(fValue, 2);
    } else {
        Serial.println("null");
    }
}

// ==========================================
// TAREAS FREERTOS
// ==========================================

/**
 * @brief Tarea asíncrona para decodificación continua de tramas GPS.
 */
static void vTaskGpsProcess(void* pvParameters) {
    (void)pvParameters;

    for (;;) {
        vProcessGps();
        vTaskDelay(pdMS_TO_TICKS(5)); // Cede tiempo de CPU para procesar buffer GPS sin saturar
    }
}

/**
 * @brief Tarea periódica de adquisición de sensores e impresión serial.
 */
static void vTaskSensorSampling(void* pvParameters) {
    (void)pvParameters;

    TickType_t xLastWakeTime = xTaskGetTickCount();
    const TickType_t xFrequency = pdMS_TO_TICKS(READ_INTERVAL_MS);

    for (;;) {
        vTaskDelayUntil(&xLastWakeTime, xFrequency);

        // ----------------------------------
        // FECHA Y HORA DESDE RTC
        // ----------------------------------
        g_stMeasurement.bIsDateTimeValid = bGetRtcDateTime(
            g_stMeasurement.acDateTime,
            sizeof(g_stMeasurement.acDateTime)
        );

        if (!g_stMeasurement.bIsDateTimeValid) {
            g_stMeasurement.acDateTime[0] = '\0';
        }

        // ----------------------------------
        // SENSOR DE pH
        // ----------------------------------
        g_stMeasurement.fPh = fReadPh();

        // ----------------------------------
        // SENSOR DE TEMPERATURA
        // ----------------------------------
        g_stMeasurement.bIsTemperatureValid = bReadTemperature(g_stMeasurement.fTemperatureC);

        if (!g_stMeasurement.bIsTemperatureValid) {
            g_stMeasurement.fTemperatureC = NAN;
        }

        // ----------------------------------
        // SENSOR DE OXÍGENO DISUELTO
        // ----------------------------------
        g_stMeasurement.fOxygenPpm = fReadOxygenPpm();

        // ----------------------------------
        // SENSOR DE TURBIDEZ
        // ----------------------------------
        g_stMeasurement.bIsTurbidityValid = bReadTurbidity(g_stMeasurement.fTurbidityNtu);

        if (!g_stMeasurement.bIsTurbidityValid) {
            g_stMeasurement.fTurbidityNtu = NAN;
        }

        // ----------------------------------
        // GPS: LATITUD Y LONGITUD
        // ----------------------------------
        g_stMeasurement.bIsGpsValid = bGetGpsCoordinates(
            g_stMeasurement.dLatitude,
            g_stMeasurement.dLongitude
        );

        if (!g_stMeasurement.bIsGpsValid) {
            g_stMeasurement.dLatitude = NAN;
            g_stMeasurement.dLongitude = NAN;
        }

        // ==================================
        // MOSTRAR MEDICIONES EN SERIAL
        // ==================================
        Serial.print("ID:");
        Serial.println(ID_NODE);

        Serial.print("FechaHora:");
        if (g_stMeasurement.bIsDateTimeValid) {
            Serial.println(g_stMeasurement.acDateTime);
        } else {
            Serial.println("null");
        }

        vPrintValue("Ph", g_stMeasurement.fPh);
        vPrintValue("Temp", g_stMeasurement.fTemperatureC);
        vPrintValue("OxigenoDisuelto", g_stMeasurement.fOxygenPpm);
        vPrintValue("Turbidez", g_stMeasurement.fTurbidityNtu);

        Serial.print("Latitud:");
        if (g_stMeasurement.bIsGpsValid) {
            Serial.println(g_stMeasurement.dLatitude, 6);
        } else {
            Serial.println("null");
        }

        Serial.print("Longitud:");
        if (g_stMeasurement.bIsGpsValid) {
            Serial.println(g_stMeasurement.dLongitude, 6);
        } else {
            Serial.println("null");
        }

        // ==================================
        // SOLICITAR TRANSMISIÓN
        // ==================================
        // ==================================
        // TRANSMISIÓN Y RESPALDO OFFLINE
        // ==================================
        bool bSent = bSendMeasurement(g_stMeasurement);

        if (!bSent || !bIsTransmissionConnected()) {
            Serial.println("TX: sin conexion -> Guardando medicion en Flash...");
            bSaveMeasurementOffline(g_stMeasurement);
        } else {
            Serial.println("TX: conectado (envio OK)");

            // Si se restablecio la conexion y existen datos pendientes, despachar un lote
            uint32_t u32PendingCount = u32GetOfflineCount();
            if (u32PendingCount > 0) {
                Serial.printf("Procesando cola offline (%u pendientes)...\n", u32PendingCount);
                u8ProcessOfflineQueue(3); // Reenvia hasta 3 registros historicos por ciclo
            }
        }
    }
}

// ==========================================
// CONFIGURACIÓN INICIAL
// ==========================================

void setup() {
    Serial.begin(BAUD_CONSOLE);
    // Inicializar almacenamiento interno en memoria Flash (LittleFS)
    bInitStorage();

    vTaskDelay(pdMS_TO_TICKS(500)); // Espera no bloqueante para inicialización serie

    // Inicializar sensores y periféricos
    vInitPh();
    vInitTemperature();
    vInitOxygen();
    vInitTurbidity();
    vInitGps();
    bInitRtc();

    // Iniciar módulo de transmisión
    vInitTransmission();

    // Crear tarea asíncrona para GPS
    xTaskCreate(
        vTaskGpsProcess,
        "TaskGpsProcess",
        2048,
        NULL,
        1,
        NULL
    );

    // Crear tarea periódica para muestreo de sensores
    xTaskCreate(
        vTaskSensorSampling,
        "TaskSensorSampling",
        4096,
        NULL,
        2,
        NULL
    );
}

// ==========================================
// BUCLE PRINCIPAL
// ==========================================

void loop() {
    // Ceder el procesador a las tareas de FreeRTOS
    vTaskDelay(pdMS_TO_TICKS(1000));
}