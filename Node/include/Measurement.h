// Define la estructura de datos de una medición de AquaTrace.
#ifndef MEASUREMENT_H
#define MEASUREMENT_H

#include <Arduino.h>
#include <math.h>

struct Measurement {
    float fPh = NAN;
    float fTemperatureC = NAN;
    float fTurbidityNtu = NAN;
    float fOxygenPpm = NAN;

    double dLatitude = NAN;
    double dLongitude = NAN;

    bool bIsTemperatureValid = false;
    bool bIsTurbidityValid = false;
    bool bIsGpsValid = false;
    bool bIsDateTimeValid = false;

    char acDateTime[32] = {0};
};

// Alias de compatibilidad para evitar romper dependencias preexistentes
typedef Measurement Measurement;

#endif // MEASUREMENT_H