#include "SensorHubBus.h"

bool SensorBus::xferWrite(const uint8_t *prefix, uint8_t prefixLength, const uint8_t *data, uint8_t length)
{
    bool ok = busWrite(prefix, prefixLength, data, length);
#ifndef SENSORHUB_NO_DEBUG
    if (debug != nullptr)
        logTransfer('W', prefix, prefixLength, data, length, ok);
#endif
    return ok;
}

bool SensorBus::xferRead(const uint8_t *prefix, uint8_t prefixLength, uint8_t *data, uint8_t length)
{
    bool ok = busRead(prefix, prefixLength, data, length);
#ifndef SENSORHUB_NO_DEBUG
    if (debug != nullptr)
        logTransfer('R', prefix, prefixLength, data, length, ok);
#endif
    return ok;
}

#ifndef SENSORHUB_NO_DEBUG
static void printHex(Stream *out, uint8_t value)
{
    out->print(' ');
    if (value < 0x10)
        out->print('0');
    out->print(value, HEX);
}
#endif

void SensorBus::logTransfer(char direction, const uint8_t *prefix, uint8_t prefixLength, const uint8_t *data, uint8_t length, bool ok)
{
#ifndef SENSORHUB_NO_DEBUG
    if (debug == nullptr)
        return;
    debug->print(direction);
    for (uint8_t i = 0; i < prefixLength; i++)
        printHex(debug, prefix[i]);
    debug->print(' ');
    debug->print(':');
    // The buffer of a failed read holds nothing useful.
    if (data != nullptr && (ok || direction == 'W'))
        for (uint8_t i = 0; i < length; i++)
            printHex(debug, data[i]);
    if (!ok)
    {
        debug->print(' ');
        debug->print('E');
        debug->print(lastError);
    }
    debug->println();
#else
    (void)direction;
    (void)prefix;
    (void)prefixLength;
    (void)data;
    (void)length;
    (void)ok;
#endif
}

bool SensorBus::write16(uint8_t reg, uint16_t value, bool littleEndian)
{
    uint8_t high = (uint8_t)(value >> 8), low = (uint8_t)(value & 0xFF);
    uint8_t bytes[2] = {littleEndian ? low : high, littleEndian ? high : low};
    return xferWrite(&reg, 1, bytes, 2);
}

bool SensorBus::update_bits(uint8_t reg, uint8_t mask, uint8_t value)
{
    uint8_t current;
    if (!xferRead(&reg, 1, &current, 1))
        return false;
    uint8_t updated = (current & ~mask) | (value & mask);
    if (updated == current)
        return true; // Nothing to change, skip the write
    return xferWrite(&reg, 1, &updated, 1);
}

bool SensorBus::read_bits(uint8_t reg, uint8_t mask, uint8_t *value)
{
    uint8_t current;
    if (value == nullptr)
    {
        lastError = SH_ERR_INVALID_ARG;
        return false;
    }
    if (!xferRead(&reg, 1, &current, 1))
        return false;
    *value = current & mask;
    return true;
}

bool SensorBus::wait_for_bits(uint8_t reg, uint8_t mask, uint8_t value, uint32_t timeoutMs, uint16_t pollMs)
{
    uint32_t start = millis();
    for (;;)
    {
        uint8_t current;
        if (!xferRead(&reg, 1, &current, 1))
            return false;
        if ((current & mask) == (value & mask))
            return true;
        if (millis() - start >= timeoutMs)
        {
            lastError = SH_ERR_TIMEOUT;
            return false;
        }
        delay(pollMs);
    }
}

int32_t SensorBus::sign_extend(uint32_t value, uint8_t bits)
{
    if (bits == 0 || bits >= 32)
        return (int32_t)value;
    uint32_t sign = 1UL << (bits - 1);
    value &= (1UL << bits) - 1;
    return (int32_t)((value ^ sign) - sign);
}

uint8_t SensorBus::crc8(const uint8_t *data, size_t length, uint8_t polynomial, uint8_t init)
{
    uint8_t crc = init;
    for (size_t i = 0; i < length; i++)
    {
        crc ^= data[i];
        for (uint8_t bit = 0; bit < 8; bit++)
            crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ polynomial) : (uint8_t)(crc << 1);
    }
    return crc;
}

uint16_t SensorBus::crc16(const uint8_t *data, size_t length, uint16_t polynomial, uint16_t init)
{
    uint16_t crc = init;
    for (size_t i = 0; i < length; i++)
    {
        crc ^= (uint16_t)data[i] << 8;
        for (uint8_t bit = 0; bit < 8; bit++)
            crc = (crc & 0x8000) ? (uint16_t)((crc << 1) ^ polynomial) : (uint16_t)(crc << 1);
    }
    return crc;
}
