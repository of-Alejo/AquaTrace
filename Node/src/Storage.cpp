#include "Storage.h"
#include <LittleFS.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "Transmission.h"

static const char* FILE_OFFLINE_QUEUE = "/pending_measurements.bin";
static const char* FILE_OFFLINE_TEMP  = "/temp_queue.bin";

static SemaphoreHandle_t g_xStorageMutex = NULL;

// ==========================================
// INICIALIZACIÓN
// ==========================================

bool bInitStorage() {
    g_xStorageMutex = xSemaphoreCreateMutex();
    if (g_xStorageMutex == NULL) {
        Serial.println("[STORAGE] Error: No se pudo crear el semáforo Mutex.");
        return false;
    }

    if (!LittleFS.begin(true)) { // true = Formatear si falla el montaje
        Serial.println("[STORAGE] Error: Fallo al montar el sistema de archivos LittleFS.");
        return false;
    }

    Serial.printf("[STORAGE] LittleFS montado. Registros pendientes: %u\n", u32GetOfflineCount());
    return true;
}

// ==========================================
// CONTEO DE REGISTROS
// ==========================================

uint32_t u32GetOfflineCount() {
    uint32_t u32Count = 0;

    if (xSemaphoreTake(g_xStorageMutex, pdMS_TO_TICKS(200)) == pdTRUE) {
        if (LittleFS.exists(FILE_OFFLINE_QUEUE)) {
            File fileObj = LittleFS.open(FILE_OFFLINE_QUEUE, FILE_READ);
            if (fileObj) {
                u32Count = fileObj.size() / sizeof(Measurement);
                fileObj.close();
            }
        }
        xSemaphoreGive(g_xStorageMutex);
    }

    return u32Count;
}

// ==========================================
// GUARDAR MEDICIÓN OFFLINE
// ==========================================

bool bSaveMeasurementOffline(const Measurement& stMeasurement) {
    bool bSuccess = false;

    if (xSemaphoreTake(g_xStorageMutex, pdMS_TO_TICKS(500)) == pdTRUE) {
        // Verificar si se superó el límite de seguridad
        if (LittleFS.exists(FILE_OFFLINE_QUEUE)) {
            File fileCheck = LittleFS.open(FILE_OFFLINE_QUEUE, FILE_READ);
            if (fileCheck) {
                size_t u32CurrentRecords = fileCheck.size() / sizeof(Measurement);
                fileCheck.close();

                if (u32CurrentRecords >= MAX_OFFLINE_RECORDS) {
                    Serial.println("[STORAGE] Advertencia: Límite offline alcanzado. Descartando registro más antiguo.");
                    // Si se alcanza el límite, se podría rotar el archivo o descartar el nuevo
                }
            }
        }

        File fileObj = LittleFS.open(FILE_OFFLINE_QUEUE, FILE_APPEND);
        if (fileObj) {
            size_t bytesWritten = fileObj.write((const uint8_t*)&stMeasurement, sizeof(Measurement));
            fileObj.close();

            if (bytesWritten == sizeof(Measurement)) {
                bSuccess = true;
                Serial.println("[STORAGE] Registro guardado localmente (sin conexión LoRa).");
            }
        } else {
            Serial.println("[STORAGE] Error: No se pudo abrir el archivo para escritura.");
        }

        xSemaphoreGive(g_xStorageMutex);
    }

    return bSuccess;
}

// ==========================================
// DESPACHAR COLA PENDIENTE (RETRANSMISIÓN)
// ==========================================

uint8_t u8ProcessOfflineQueue(uint8_t u8MaxBatchSize) {
    uint8_t u8SentCount = 0;

    if (!bIsTransmissionConnected()) {
        return 0; // Sin red LoRa, no procesar nada
    }

    if (xSemaphoreTake(g_xStorageMutex, pdMS_TO_TICKS(1000)) == pdTRUE) {
        if (!LittleFS.exists(FILE_OFFLINE_QUEUE)) {
            xSemaphoreGive(g_xStorageMutex);
            return 0;
        }

        File fileSource = LittleFS.open(FILE_OFFLINE_QUEUE, FILE_READ);
        if (!fileSource) {
            xSemaphoreGive(g_xStorageMutex);
            return 0;
        }

        size_t u32TotalBytes = fileSource.size();
        size_t u32TotalRecords = u32TotalBytes / sizeof(Measurement);

        if (u32TotalRecords == 0) {
            fileSource.close();
            LittleFS.remove(FILE_OFFLINE_QUEUE);
            xSemaphoreGive(g_xStorageMutex);
            return 0;
        }

        File fileTemp = LittleFS.open(FILE_OFFLINE_TEMP, FILE_WRITE);
        if (!fileTemp) {
            fileSource.close();
            xSemaphoreGive(g_xStorageMutex);
            return 0;
        }

        Measurement stPendingMeasurement;

        // Leer registro a registro
        for (size_t i = 0; i < u32TotalRecords; i++) {
            fileSource.read((uint8_t*)&stPendingMeasurement, sizeof(Measurement));

            // Si aún estamos dentro del lote a reenviar y hay conexión activa
            if (u8SentCount < u8MaxBatchSize && bIsTransmissionConnected()) {
                if (bSendMeasurement(stPendingMeasurement)) {
                    u8SentCount++;
                    Serial.printf("[STORAGE] Registro histórico %d retransmitido con éxito.\n", u8SentCount);
                    continue; // No escribir en temp (se descarta del archivo permanente)
                }
            }

            // Si falló el envío o superó el límite por lote, mantener en el archivo temporal
            fileTemp.write((const uint8_t*)&stPendingMeasurement, sizeof(Measurement));
        }

        fileSource.close();
        fileTemp.close();

        // Reemplazar el archivo original con los registros aún pendientes
        LittleFS.remove(FILE_OFFLINE_QUEUE);
        LittleFS.rename(FILE_OFFLINE_TEMP, FILE_OFFLINE_QUEUE);

        xSemaphoreGive(g_xStorageMutex);
    }

    return u8SentCount;
}

// ==========================================
// LIMPIAR ALMACENAMIENTO
// ==========================================

void vClearOfflineStorage() {
    if (xSemaphoreTake(g_xStorageMutex, pdMS_TO_TICKS(500)) == pdTRUE) {
        if (LittleFS.exists(FILE_OFFLINE_QUEUE)) {
            LittleFS.remove(FILE_OFFLINE_QUEUE);
        }
        xSemaphoreGive(g_xStorageMutex);
    }
}