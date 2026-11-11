#ifndef STORAGE_H
#define STORAGE_H

#include <Arduino.h>
#include "Measurement.h"

// Configuración del búfer local
constexpr uint32_t MAX_OFFLINE_RECORDS = 5000; // Límite de seguridad para cuidar la Flash

/**
 * @brief Inicializa el sistema de archivos LittleFS y crea el semáforo Mutex.
 * @return true si se montó e inicializó correctamente.
 */
bool bInitStorage();

/**
 * @brief Guarda una medición en el archivo binario de almacenamiento offline.
 * @param stMeasurement Estructura de datos a guardar.
 * @return true si la escritura fue exitosa.
 */
bool bSaveMeasurementOffline(const Measurement& stMeasurement);

/**
 * @brief Obtiene la cantidad de registros actualmente almacenados pendientes de envío.
 * @return Número de registros en el búfer local.
 */
uint32_t u32GetOfflineCount();

/**
 * @brief Intenta enviar un lote de registros pendientes por el canal de transmisión.
 * @param u8MaxBatchSize Número máximo de registros a retransmitir en esta iteración.
 * @return Número de registros enviados y eliminados con éxito.
 */
uint8_t u8ProcessOfflineQueue(uint8_t u8MaxBatchSize = 5);

/**
 * @brief Elimina todos los registros fuera de línea almacenados (Reset de cola).
 */
void vClearOfflineStorage();

#endif // STORAGE_H