// Gestiona WiFi y HTTP en segundo plano mediante FreeRTOS.

#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <math.h>

#include "Config.h"
#include "Measurement.h"
#include "Transmission.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"

// ==========================================
// CONFIGURACIÓN WIFI Y SERVIDOR
// ==========================================

static const char* pcWifiSsid = "Pixel_Adrian";
static const char* pcWifiPassword = "Hondai7890";
static const char* pcServerUrl = "http://10.217.248.109:5000/sensores";

// ==========================================
// CONFIGURACIÓN DE TRANSMISIÓN
// ==========================================

static constexpr uint32_t HTTP_TIMEOUT_MS = 5000;
static constexpr uint32_t RECONNECT_INTERVAL_MS = 5000;

// Cola de una posición para conservar la medición más reciente
static QueueHandle_t g_xMeasurementQueue = nullptr;
static volatile bool g_bWifiConnected = false;

// ==========================================
// CONVERTIR VALORES A STRING JSON
// ==========================================

static String strNumberToJson(float fValue) {
    if (!isfinite(fValue)) {
        return "null";
    }
    return String(fValue, 2);
}

static String strCoordinateToJson(double dValue) {
    if (!isfinite(dValue)) {
        return "null";
    }
    return String(dValue, 6);
}

// ==========================================
// CONSTRUIR JSON
// ==========================================

static String strBuildJson(const Measurement &stMeasurement) {
    String strJson = "{";

    strJson += "\"id_boya\":" + String(ID_NODE);
    strJson += ",\"fecha_hora\":";

    if (stMeasurement.bIsDateTimeValid && stMeasurement.acDateTime[0] != '\0') {
        strJson += "\"";
        strJson += stMeasurement.acDateTime;
        strJson += "\"";
    } else {
        strJson += "null";
    }

    strJson += ",\"temperatura\":";
    strJson += stMeasurement.bIsTemperatureValid
        ? strNumberToJson(stMeasurement.fTemperatureC)
        : "null";

    strJson += ",\"ph\":";
    strJson += strNumberToJson(stMeasurement.fPh);

    strJson += ",\"turbidez\":";
    strJson += stMeasurement.bIsTurbidityValid
        ? strNumberToJson(stMeasurement.fTurbidityNtu)
        : "null";

    strJson += ",\"oxigeno_disuelto\":";
    strJson += strNumberToJson(stMeasurement.fOxygenPpm);

    strJson += ",\"latitud\":";
    strJson += stMeasurement.bIsGpsValid
        ? strCoordinateToJson(stMeasurement.dLatitude)
        : "null";

    strJson += ",\"longitud\":";
    strJson += stMeasurement.bIsGpsValid
        ? strCoordinateToJson(stMeasurement.dLongitude)
        : "null";

    strJson += "}";

    return strJson;
}

// ==========================================
// TAREA INDEPENDIENTE DE TRANSMISIÓN
// ==========================================

static void vTaskTransmission(void *pvParameters) {
    (void)pvParameters;

    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.begin(pcWifiSsid, pcWifiPassword);

    uint32_t u32LastAttemptMs = millis();

    for (;;) {
        // ----------------------------------
        // VERIFICAR CONEXIÓN WIFI
        // ----------------------------------
        if (WiFi.status() != WL_CONNECTED) {
            g_bWifiConnected = false;

            if (millis() - u32LastAttemptMs >= RECONNECT_INTERVAL_MS) {
                u32LastAttemptMs = millis();
                WiFi.disconnect();
                WiFi.begin(pcWifiSsid, pcWifiPassword);
            }

            vTaskDelay(pdMS_TO_TICKS(300));
            continue;
        }

        g_bWifiConnected = true;

        // ----------------------------------
        // ESPERAR UNA MEDICIÓN
        // ----------------------------------
        Measurement stMeasurement;

        if (xQueueReceive(
                g_xMeasurementQueue,
                &stMeasurement,
                pdMS_TO_TICKS(500)
            ) != pdTRUE) {
            continue;
        }

        // ----------------------------------
        // CONSTRUIR Y ENVIAR JSON
        // ----------------------------------
        const String strJsonPayload = strBuildJson(stMeasurement);

        HTTPClient http;
        http.setTimeout(HTTP_TIMEOUT_MS);

        if (http.begin(pcServerUrl)) {
            http.addHeader("Content-Type", "application/json");

            const int iHttpStatusCode = http.POST(strJsonPayload);
            http.end();

            (void)iHttpStatusCode;
        }
    }
}

// ==========================================
// INICIALIZAR TRANSMISIÓN
// ==========================================

void vInitTransmission() {
    g_bWifiConnected = false;

    // Crear cola de una sola medición
    g_xMeasurementQueue = xQueueCreate(1, sizeof(Measurement));

    if (g_xMeasurementQueue == nullptr) {
        return;
    }

    // Crear tarea independiente en FreeRTOS
    xTaskCreate(
        vTaskTransmission,
        "TaskTransmission",
        8192,
        nullptr,
        1,
        nullptr
    );
}

// ==========================================
// ENVIAR MEDICIÓN A LA COLA
// ==========================================

bool bSendMeasurement(const Measurement &stMeasurement) {
    if (g_xMeasurementQueue == nullptr) {
        return false;
    }

    // Sobrescribe la medición anterior si está pendiente
    return xQueueOverwrite(
        g_xMeasurementQueue,
        &stMeasurement
    ) == pdPASS;
}

// ==========================================
// CONSULTAR ESTADO DE CONEXIÓN
// ==========================================

bool bIsTransmissionConnected() {
    return g_bWifiConnected;
}