#ifndef SENSOR_HUB_TEMPLATES_H
#define SENSOR_HUB_TEMPLATES_H

#include "SensorHub.h"

#ifdef __cplusplus

template <typename A>
A SensorHub::assemble(const uint8_t *bytes, uint8_t count, bool littleEndian)
{
    A value = 0;
    for (uint8_t i = 0; i < count; i++)
        value |= (A)bytes[i] << (8 * (littleEndian ? i : (count - 1 - i)));
    return value;
}

template <typename T>
bool SensorHub::i2c_read_Xbit_LE(uint8_t reg, T *const data, uint8_t length)
{
    uint8_t l = (length + 7) / 8;
    uint8_t bytes[8];
    if (data == nullptr || l == 0 || l > sizeof(T) || l > sizeof(bytes))
    {
        lastError = SH_ERR_INVALID_ARG;
        return false;
    }
    if (!readBytes(&reg, 1, bytes, l))
        return false;

    T tempData = sizeof(T) > 4 ? (T)assemble<uint64_t>(bytes, l, true)
                               : (T)assemble<uint32_t>(bytes, l, true);
    if (length % 8)
        tempData >>= (8 - length % 8);

    *data = tempData;
    return true;
}

template <typename T>
bool SensorHub::i2c_read_Xbit(uint8_t reg, T *const data, uint8_t length)
{
    uint8_t l = (length + 7) / 8;
    uint8_t bytes[8];
    if (data == nullptr || l == 0 || l > sizeof(T) || l > sizeof(bytes))
    {
        lastError = SH_ERR_INVALID_ARG;
        return false;
    }
    if (!readBytes(&reg, 1, bytes, l))
        return false;

    T tempData = sizeof(T) > 4 ? (T)assemble<uint64_t>(bytes, l, false)
                               : (T)assemble<uint32_t>(bytes, l, false);
    if (length % 8)
        tempData >>= (8 - length % 8);

    *data = tempData;
    return true;
}

#endif // __cplusplus
#endif // SENSOR_HUB_TEMPLATES_H
