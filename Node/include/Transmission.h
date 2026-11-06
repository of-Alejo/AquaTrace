// Declara las funciones de transmisión WiFi en segundo plano de AquaTrace.
#ifndef TRANSMISSION_H
#define TRANSMISSION_H

#include "Measurement.h"

void vInitTransmission();
bool bSendMeasurement(const Measurement &stMeasurement);
bool bIsTransmissionConnected();

#endif // TRANSMISSION_H