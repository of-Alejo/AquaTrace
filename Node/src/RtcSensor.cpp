// Implementa el reloj RTC DS1302 y entrega la fecha/hora local de Colombia.

#include <Arduino.h>
#include <stdio.h>

#include <ThreeWire.h>
#include <RtcDS1302.h>

#include "Config.h"
#include "RTCSensor.h"

// ==========================================
// CONFIGURACIÓN DEL RTC DS1302
// ==========================================

// Conexión ThreeWire: DAT, CLK, RST
static ThreeWire g_rtcWire(
    PIN_RTC_DAT,
    PIN_RTC_CLK,
    PIN_RTC_RST
);

static RtcDS1302<ThreeWire> g_rtc(g_rtcWire);

static bool g_bRtcAvailable = false;

// ==========================================
// INICIALIZAR RTC
// ==========================================

bool bInitRtc() {
    g_rtc.Begin();

    // Permitir escritura en el módulo
    g_rtc.SetIsWriteProtected(false);

    // Comprobar si el RTC tiene una fecha válida
    if (!g_rtc.IsDateTimeValid()) {
        // Ajustar con la fecha y hora de compilación del firmware
        const RtcDateTime stCompileDateTime(
            __DATE__,
            __TIME__
        );

        g_rtc.SetDateTime(stCompileDateTime);
    }

    // Comprobar si el reloj está funcionando
    if (!g_rtc.GetIsRunning()) {
        g_rtc.SetIsRunning(true);
    }

    // Verificar disponibilidad
    g_bRtcAvailable = g_rtc.IsDateTimeValid();

    return g_bRtcAvailable;
}

// ==========================================
// OBTENER FECHA Y HORA
// ==========================================

bool bGetRtcDateTime(char *pcDestination, size_t xCapacity) {
    if (!g_bRtcAvailable || pcDestination == nullptr || xCapacity < 26) {
        if (pcDestination != nullptr && xCapacity > 0) {
            pcDestination[0] = '\0';
        }
        return false;
    }

    // Obtener fecha y hora del DS1302
    const RtcDateTime stNow = g_rtc.GetDateTime();

    // Verificar que la fecha sea válida
    if (!stNow.IsValid()) {
        pcDestination[0] = '\0';
        return false;
    }

    // Formato ISO 8601 con zona horaria de Colombia (UTC-5)
    snprintf(
        pcDestination,
        xCapacity,
        "%04u-%02u-%02uT%02u:%02u:%02u-05:00",
        static_cast<unsigned>(stNow.Year()),
        static_cast<unsigned>(stNow.Month()),
        static_cast<unsigned>(stNow.Day()),
        static_cast<unsigned>(stNow.Hour()),
        static_cast<unsigned>(stNow.Minute()),
        static_cast<unsigned>(stNow.Second())
    );

    return true;
}