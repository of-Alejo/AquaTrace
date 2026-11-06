// Declara las funciones de comunicación Modbus-RTU con el sensor de turbidez.
#ifndef TURBIDITY_SENSOR_H
#define TURBIDITY_SENSOR_H

void vInitTurbidity();
bool bReadTurbidity(float &fNtu);

#endif // TURBIDITY_SENSOR_H