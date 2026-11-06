
// Declara las funciones de transmisión WiFi en segundo plano de AquaTrace.

#ifndef TRANSMISION_H
#define TRANSMISION_H

#include "Medicion.h"

void iniciarTransmision();

bool enviarMedicion(const Medicion &medicion);

bool transmisionConectada();

#endif
