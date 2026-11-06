
// Gestiona WiFi y HTTP en segundo plano sin bloquear las mediciones de AquaTrace.

#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <math.h>

#include "Configuracion.h"
#include "Medicion.h"
#include "Transmision.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"

// ==========================================
// CONFIGURACIÓN WIFI
// ==========================================

static const char* WIFI_SSID = "Pixel_Adrian";
static const char* WIFI_PASSWORD = "Hondai7890";

static const char* SERVER_URL =
    "http://10.217.248.109:5000/sensores";

// ==========================================
// CONFIGURACIÓN DE TRANSMISIÓN
// ==========================================

static constexpr uint32_t TIMEOUT_HTTP_MS = 5000;
static constexpr uint32_t INTERVALO_RECONEXION_MS = 5000;

// Cola de una posición: conserva la medición más reciente.
static QueueHandle_t colaMediciones = nullptr;

static volatile bool wifiConectado = false;

// ==========================================
// CONVERTIR VALORES A JSON
// ==========================================

static String numeroJSON(float valor) {

    if (!isfinite(valor)) {
        return "null";
    }

    return String(valor, 2);
}

static String coordenadaJSON(double valor) {

    if (!isfinite(valor)) {
        return "null";
    }

    return String(valor, 6);
}

// ==========================================
// CONSTRUIR JSON
// ==========================================

static String construirJSON(const Medicion &medicion) {

    String json = "{";

    json += "\"id_boya\":" + String(ID_BOYA);

    json += ",\"fecha_hora\":";

    if (medicion.fechaHoraValida &&
        medicion.fechaHora[0] != '\0') {

        json += "\"";
        json += medicion.fechaHora;
        json += "\"";

    } else {
        json += "null";
    }

    json += ",\"temperatura\":";

    json += medicion.temperaturaValida
        ? numeroJSON(medicion.temperaturaC)
        : "null";

    json += ",\"ph\":";
    json += numeroJSON(medicion.ph);

    json += ",\"turbidez\":";

    json += medicion.turbidezValida
        ? numeroJSON(medicion.turbidezNTU)
        : "null";

    json += ",\"oxigeno_disuelto\":";
    json += numeroJSON(medicion.oxigenoPpm);

    json += ",\"latitud\":";

    json += medicion.gpsValido
        ? coordenadaJSON(medicion.latitud)
        : "null";

    json += ",\"longitud\":";

    json += medicion.gpsValido
        ? coordenadaJSON(medicion.longitud)
        : "null";

    json += "}";

    return json;
}

// ==========================================
// TAREA INDEPENDIENTE DE TRANSMISIÓN
// ==========================================

static void tareaTransmision(void *parametros) {

    (void)parametros;

    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);

    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    uint32_t ultimoIntento = millis();

    while (true) {

        // ----------------------------------
        // VERIFICAR CONEXIÓN WIFI
        // ----------------------------------

        if (WiFi.status() != WL_CONNECTED) {

            wifiConectado = false;

            // Reintentar sin bloquear el programa principal.
            if (millis() - ultimoIntento >=
                INTERVALO_RECONEXION_MS) {

                ultimoIntento = millis();

                WiFi.disconnect();
                WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
            }

            vTaskDelay(pdMS_TO_TICKS(300));

            continue;
        }

        wifiConectado = true;

        // ----------------------------------
        // ESPERAR UNA MEDICIÓN
        // ----------------------------------

        Medicion medicion;

        if (xQueueReceive(
                colaMediciones,
                &medicion,
                pdMS_TO_TICKS(500)
            ) != pdTRUE) {

            continue;
        }

        // ----------------------------------
        // CONSTRUIR JSON
        // ----------------------------------

        const String jsonPayload =
            construirJSON(medicion);

        // ----------------------------------
        // ENVIAR PETICIÓN HTTP
        // ----------------------------------

        HTTPClient http;

        http.setTimeout(TIMEOUT_HTTP_MS);

        if (http.begin(SERVER_URL)) {

            http.addHeader(
                "Content-Type",
                "application/json"
            );

            const int codigoHTTP =
                http.POST(jsonPayload);

            // Liberar recursos.
            http.end();

            // No imprimir mensajes de red en Serial.
            (void)codigoHTTP;
        }

        // Si falla HTTP, el proceso principal continúa.
    }
}

// ==========================================
// INICIALIZAR TRANSMISIÓN
// ==========================================

void iniciarTransmision() {

    wifiConectado = false;

    // Crear cola de una sola medición.
    colaMediciones = xQueueCreate(
        1,
        sizeof(Medicion)
    );

    if (colaMediciones == nullptr) {
        return;
    }

    // Crear tarea independiente.
    xTaskCreate(
        tareaTransmision,
        "TareaTransmision",
        8192,
        nullptr,
        1,
        nullptr
    );
}

// ==========================================
// ENVIAR MEDICIÓN A LA COLA
// ==========================================

bool enviarMedicion(const Medicion &medicion) {

    if (colaMediciones == nullptr) {
        return false;
    }

    // Sobrescribe la medición anterior si todavía está pendiente.
    return xQueueOverwrite(
        colaMediciones,
        &medicion
    ) == pdPASS;
}

// ==========================================
// CONSULTAR ESTADO DE CONEXIÓN
// ==========================================

bool transmisionConectada() {

    return wifiConectado;
}
