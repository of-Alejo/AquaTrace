
// Coordina las mediciones de AquaTrace y solicita su transmisión sin bloquear el ciclo principal.

#include <Arduino.h>
#include <math.h>

#include "Configuracion.h"
#include "Medicion.h"

#include "SensorPH.h"
#include "SensorTemperatura.h"
#include "SensorOxigeno.h"
#include "SensorTurbidez.h"
#include "SensorGPS.h"
#include "SensorRTC.h"
#include "Transmision.h"

// ==========================================
// VARIABLE GLOBAL DE MEDICIÓN
// ==========================================

Medicion medicion;

// ==========================================
// CONFIGURACIÓN INICIAL
// ==========================================

void setup() {

    Serial.begin(BAUD_CONSOLA);
    delay(500);

    // Inicializar sensores.
    iniciarPH();
    iniciarTemperatura();
    iniciarOxigeno();
    iniciarTurbidez();
    iniciarGPS();
    iniciarRTC();

    // Iniciar transmisión en segundo plano.
    iniciarTransmision();
}

// ==========================================
// MOSTRAR VALOR NUMÉRICO O NULL
// ==========================================

void imprimirValor(const char* nombre, float valor) {

    Serial.print(nombre);
    Serial.print(":");

    if (isfinite(valor)) {
        Serial.println(valor, 2);
    } else {
        Serial.println("null");
    }
}

// ==========================================
// BUCLE PRINCIPAL
// ==========================================

void loop() {

    static unsigned long ultimaLectura = 0;

    // Procesar continuamente datos GPS.
    procesarGPS();

    // Lectura de sensores cada 2 segundos.
    if (millis() - ultimaLectura >= INTERVALO_LECTURA_MS) {

        ultimaLectura = millis();

        // ----------------------------------
        // FECHA Y HORA DESDE RTC
        // ----------------------------------

        medicion.fechaHoraValida =
            obtenerFechaHoraRTC(
                medicion.fechaHora,
                sizeof(medicion.fechaHora)
            );

        if (!medicion.fechaHoraValida) {
            medicion.fechaHora[0] = '\0';
        }

        // ----------------------------------
        // SENSOR DE pH
        // ----------------------------------

        medicion.ph = leerPH();

        // ----------------------------------
        // SENSOR DE TEMPERATURA
        // ----------------------------------

        medicion.temperaturaValida =
            leerTemperatura(medicion.temperaturaC);

        if (!medicion.temperaturaValida) {
            medicion.temperaturaC = NAN;
        }

        // ----------------------------------
        // SENSOR DE OXÍGENO DISUELTO
        // ----------------------------------

        medicion.oxigenoPpm = leerOxigenoPpm();

        // ----------------------------------
        // SENSOR DE TURBIDEZ
        // ----------------------------------

        medicion.turbidezValida =
            leerTurbidez(medicion.turbidezNTU);

        if (!medicion.turbidezValida) {
            medicion.turbidezNTU = NAN;
        }

        // ----------------------------------
        // GPS: LATITUD Y LONGITUD
        // ----------------------------------

        medicion.gpsValido =
            obtenerCoordenadas(
                medicion.latitud,
                medicion.longitud
            );

        if (!medicion.gpsValido) {
            medicion.latitud = NAN;
            medicion.longitud = NAN;
        }

        // ==================================
        // MOSTRAR MEDICIONES EN SERIAL
        // ==================================

        Serial.print("ID:");
        Serial.println(ID_BOYA);

        Serial.print("FechaHora:");

        if (medicion.fechaHoraValida) {
            Serial.println(medicion.fechaHora);
        } else {
            Serial.println("null");
        }

        imprimirValor("Ph", medicion.ph);

        imprimirValor("Temp", medicion.temperaturaC);

        imprimirValor(
            "OxigenoDisuelto",
            medicion.oxigenoPpm
        );

        imprimirValor(
            "Turbidez",
            medicion.turbidezNTU
        );

        Serial.print("Latitud:");

        if (medicion.gpsValido) {
            Serial.println(medicion.latitud, 6);
        } else {
            Serial.println("null");
        }

        Serial.print("Longitud:");

        if (medicion.gpsValido) {
            Serial.println(medicion.longitud, 6);
        } else {
            Serial.println("null");
        }

        // ==================================
        // SOLICITAR TRANSMISIÓN
        // ==================================

        enviarMedicion(medicion);

        // Mostrar estado de conexión.
        Serial.print("TX:");

        if (transmisionConectada()) {
            Serial.println("conectado");
        } else {
            Serial.println("sin conexion");
        }

        Serial.println("............................................");
    }
}
