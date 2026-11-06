
// Implementa el reloj DS1302 y entrega la fecha/hora local de Colombia.

#include <Arduino.h>
#include <stdio.h>

#include <ThreeWire.h>
#include <RtcDS1302.h>

#include "Configuracion.h"
#include "SensorRTC.h"

// ==========================================
// CONFIGURACIÓN DEL RTC DS1302
// ==========================================

// Orden de conexión de ThreeWire:
// DAT, CLK, RST

static ThreeWire cableRTC(
    PIN_RTC_DAT,
    PIN_RTC_CLK,
    PIN_RTC_RST
);

static RtcDS1302<ThreeWire> rtc(cableRTC);

static bool rtcDisponible = false;

// ==========================================
// INICIALIZAR RTC
// ==========================================

bool iniciarRTC() {

    rtc.Begin();

    // Permitir escritura en el módulo.
    rtc.SetIsWriteProtected(false);

    // Comprobar si el RTC tiene una fecha válida.
    if (!rtc.IsDateTimeValid()) {

        // Ajustar inicialmente con la fecha y hora
        // de compilación del firmware.
        const RtcDateTime fechaCompilacion(
            __DATE__,
            __TIME__
        );

        rtc.SetDateTime(fechaCompilacion);
    }

    // Comprobar si el reloj está funcionando.
    if (!rtc.GetIsRunning()) {
        rtc.SetIsRunning(true);
    }

    // Verificar nuevamente la disponibilidad.
    rtcDisponible = rtc.IsDateTimeValid();

    return rtcDisponible;
}

// ==========================================
// OBTENER FECHA Y HORA
// ==========================================

bool obtenerFechaHoraRTC(
    char *destino,
    size_t capacidad
) {

    if (
        !rtcDisponible ||
        destino == nullptr ||
        capacidad < 26
    ) {
        if (destino != nullptr && capacidad > 0) {
            destino[0] = '\0';
        }

        return false;
    }

    // Obtener fecha y hora del DS1302.
    const RtcDateTime ahora = rtc.GetDateTime();

    // Verificar que la fecha sea válida.
    if (!ahora.IsValid()) {
        destino[0] = '\0';
        return false;
    }

    // Formato ISO 8601 con zona horaria de Colombia.
    snprintf(
        destino,
        capacidad,
        "%04u-%02u-%02uT%02u:%02u:%02u-05:00",
        static_cast<unsigned>(ahora.Year()),
        static_cast<unsigned>(ahora.Month()),
        static_cast<unsigned>(ahora.Day()),
        static_cast<unsigned>(ahora.Hour()),
        static_cast<unsigned>(ahora.Minute()),
        static_cast<unsigned>(ahora.Second())
    );

    return true;
}
