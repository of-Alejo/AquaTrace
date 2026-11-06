/**
 * @file modbus_crc.cpp
 * @brief Implementación del CRC16 Modbus RTU.
 */
#include "modbus_crc.h"

uint16_t crc16Modbus(const uint8_t *pu8Bytes, size_t szLen) {
    uint16_t u16Crc = 0xFFFF;

    for (size_t szIndex = 0; szIndex < szLen; szIndex++) {
        u16Crc ^= pu8Bytes[szIndex];

        for (uint8_t u8Bit = 0; u8Bit < 8; u8Bit++) {
            if (u16Crc & 0x0001) {
                u16Crc = (u16Crc >> 1) ^ 0xA001;
            } else {
                u16Crc >>= 1;
            }
        }
    }

    return u16Crc;
}