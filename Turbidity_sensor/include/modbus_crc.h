#pragma once

#include <stddef.h>
#include <stdint.h>

// Calcula el CRC16 Modbus (polinomio 0xA001, inicial 0xFFFF).
// En la trama se envia primero el byte bajo y luego el alto.
uint16_t crc16Modbus(const uint8_t *pu8Bytes, size_t szLen);