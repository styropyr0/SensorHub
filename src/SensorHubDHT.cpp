#include "SensorHubDHT.h"

SensorHubDHT::SensorHubDHT(uint8_t pin, uint8_t type) : pin(pin), type(type)
{
    // Loop iterations in one millisecond, used as the timeout of every pulse.
#if defined(microsecondsToClockCycles)
    maxCycles = microsecondsToClockCycles(1000);
#else
    maxCycles = 100000UL;
#endif
}

void SensorHubDHT::begin()
{
    pinMode(pin, INPUT_PULLUP);
}

// Counts loop iterations while the line stays at a level. Comparing two counts
// decodes a bit without calling micros(), which keeps it accurate on slow MCUs.
uint32_t SensorHubDHT::expectPulse(bool level)
{
    uint32_t cycles = 0;
    while ((digitalRead(pin) != 0) == level)
    {
        if (cycles++ >= maxCycles)
            return 0;
    }
    return cycles;
}

bool SensorHubDHT::read(bool force)
{
    uint32_t now = millis();
    uint16_t interval = type == SH_DHT11 ? 1000 : 2000;
    if (!force && hasRead && now - lastRead < interval)
        return lastError == SH_OK;
    lastRead = now;
    hasRead = true;

    uint8_t data[5] = {0, 0, 0, 0, 0};

    // Start signal: hold the line low, then release it.
    pinMode(pin, OUTPUT);
    digitalWrite(pin, LOW);
    if (type == SH_DHT11)
        delay(20);
    else
        delayMicroseconds(1100);
    pinMode(pin, INPUT_PULLUP);
    delayMicroseconds(40);

    // The 40 bits take about 5 ms, an interrupt in the middle would corrupt them.
    noInterrupts();
    bool ok = expectPulse(false) != 0 && expectPulse(true) != 0;
    for (uint8_t i = 0; ok && i < 40; i++)
    {
        uint32_t low = expectPulse(false);
        uint32_t high = expectPulse(true);
        if (low == 0 || high == 0)
        {
            ok = false;
            break;
        }
        data[i >> 3] <<= 1;
        if (high > low)
            data[i >> 3] |= 1;
    }
    interrupts();

    if (!ok)
    {
        lastError = SH_ERR_TIMEOUT;
        return false;
    }
    if ((uint8_t)(data[0] + data[1] + data[2] + data[3]) != data[4])
    {
        lastError = SH_ERR_CHECKSUM;
        return false;
    }

    if (type == SH_DHT11)
    {
        humidityX10 = data[0] * 10 + data[1];
        temperatureX10 = data[2] * 10 + (data[3] & 0x0F);
        if (data[3] & 0x80)
            temperatureX10 = -temperatureX10;
    }
    else
    {
        humidityX10 = (int16_t)(((uint16_t)data[0] << 8) | data[1]);
        temperatureX10 = (int16_t)(((uint16_t)(data[2] & 0x7F) << 8) | data[3]);
        if (data[2] & 0x80)
            temperatureX10 = -temperatureX10;
    }

    lastError = SH_OK;
    return true;
}
