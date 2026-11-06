// Implementa la recepción asíncrona de datos GPS y cálculo de fecha/hora para Colombia.

#include <Arduino.h>
#include <TinyGPSPlus.h>
#include <stdio.h>

#include "Config.h"
#include "GpsSensor.h"

static TinyGPSPlus g_objGps;
static HardwareSerial g_gpsSerial(2);

void vInitGps() {
    g_gpsSerial.begin(
        BAUD_GPS,
        SERIAL_8N1,
        PIN_GPS_RX,
        PIN_GPS_TX
    );
}

void vProcessGps() {
    while (g_gpsSerial.available() > 0) {
        g_objGps.encode(g_gpsSerial.read());
    }
}

bool bGetGpsCoordinates(double &dLatitude, double &dLongitude) {
    vProcessGps();

    const bool bValid =
        g_objGps.location.isValid() &&
        g_objGps.location.age() < MAX_GPS_AGE_MS;

    if (!bValid) {
        dLatitude = NAN;
        dLongitude = NAN;
        return false;
    }

    dLatitude = g_objGps.location.lat();
    dLongitude = g_objGps.location.lng();
    return true;
}

static bool bIsLeapYear(int iYear) {
    return (iYear % 4 == 0 && iYear % 100 != 0) ||
           (iYear % 400 == 0);
}

static int iGetDaysInMonth(int iYear, int iMonth) {
    const int arrDays[] = {
        31, 28, 31, 30, 31, 30,
        31, 31, 30, 31, 30, 31
    };

    if (iMonth == 2 && bIsLeapYear(iYear)) {
        return 29;
    }

    return arrDays[iMonth - 1];
}

bool bGetGpsColombiaDateTime(char *pcDestination, size_t xCapacity) {
    vProcessGps();

    if (pcDestination == nullptr || xCapacity < 26) {
        return false;
    }

    const bool bValid =
        g_objGps.date.isValid() &&
        g_objGps.time.isValid() &&
        g_objGps.date.age() < MAX_GPS_AGE_MS &&
        g_objGps.time.age() < MAX_GPS_AGE_MS;

    if (!bValid) {
        pcDestination[0] = '\0';
        return false;
    }

    int iYear = g_objGps.date.year();
    int iMonth = g_objGps.date.month();
    int iDay = g_objGps.date.day();

    int iHour = static_cast<int>(g_objGps.time.hour()) - 5;
    const int iMinute = g_objGps.time.minute();
    const int iSecond = g_objGps.time.second();

    if (iHour < 0) {
        iHour += 24;
        iDay--;

        if (iDay < 1) {
            iMonth--;

            if (iMonth < 1) {
                iMonth = 12;
                iYear--;
            }

            iDay = iGetDaysInMonth(iYear, iMonth);
        }
    }

    snprintf(
        pcDestination,
        xCapacity,
        "%04d-%02d-%02dT%02d:%02d:%02d-05:00",
        iYear,
        iMonth,
        iDay,
        iHour,
        iMinute,
        iSecond
    );

    return true;
}