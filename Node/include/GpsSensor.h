// Declara las funciones para la gestión del módulo GPS.
#ifndef GPS_SENSOR_H
#define GPS_SENSOR_H

#include <Arduino.h>

void vInitGps();
void vProcessGps();
bool bGetGpsCoordinates(double &dLatitude, double &dLongitude);
bool bGetGpsColombiaDateTime(char *pcDestination, size_t xCapacity);

#endif // GPS_SENSOR_H