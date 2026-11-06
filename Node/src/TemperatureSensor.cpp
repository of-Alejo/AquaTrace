// Implementa la lectura no bloqueante del sensor DS18B20.

#include <Arduino.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <math.h>

#include "Config.h"
#include "TemperatureSensor.h"

static OneWire g_oneWireBus(PIN_TEMP);
static DallasTemperature g_tempSensor(&g_oneWireBus);

void vInitTemperature() {
    g_tempSensor.begin();
    g_tempSensor.setWaitForConversion(false);
    g_tempSensor.requestTemperatures();
}

bool bReadTemperature(float &fTemperatureC) {
    fTemperatureC = g_tempSensor.getTempCByIndex(0);

    const bool bValid =
        fTemperatureC != DEVICE_DISCONNECTED_C &&
        isfinite(fTemperatureC) &&
        fTemperatureC >= -55.0f &&
        fTemperatureC <= 125.0f;

    // Solicita la siguiente conversión de forma asíncrona
    g_tempSensor.requestTemperatures();

    if (!bValid) {
        fTemperatureC = NAN;
        return false;
    }

    return true;
}