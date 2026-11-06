// Declara las funciones para inicializar y consultar el RTC DS1302.
#ifndef RTC_SENSOR_H
#define RTC_SENSOR_H

#include <Arduino.h>

bool bInitRtc();
bool bGetRtcDateTime(char *pcDestination, size_t xCapacity);

#endif // RTC_SENSOR_H