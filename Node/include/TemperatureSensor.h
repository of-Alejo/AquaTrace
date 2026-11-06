// Declara las funciones de lectura del sensor de temperatura DS18B20.
#ifndef TEMPERATURE_SENSOR_H
#define TEMPERATURE_SENSOR_H

void vInitTemperature();
bool bReadTemperature(float &fTemperatureC);

#endif // TEMPERATURE_SENSOR_H