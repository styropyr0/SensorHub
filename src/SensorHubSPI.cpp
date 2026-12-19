#include "SensorHubSPI.h"

SensorHubSPI::SensorHubSPI(uint8_t csPin, uint32_t clock, uint8_t spiMode)
    : clock(clock), cs(csPin), spiMode(spiMode)
{
}

bool SensorHubSPI::begin()
{
    return begin(*spi, true);
}

bool SensorHubSPI::begin(SPIClass &bus, bool initBus)
{
    spi = &bus;
    // Deselect before the bus starts so the sensor never sees a stray clock.
    digitalWrite(cs, HIGH);
    pinMode(cs, OUTPUT);
    digitalWrite(cs, HIGH);
    if (initBus)
        bus.begin();
    started = true;
    lastError = SH_OK;
    return true;
}

void SensorHubSPI::set_rw_flags(uint8_t readOr, uint8_t writeOr, uint8_t addressMask)
{
    this->readOr = readOr;
    this->writeOr = writeOr;
    this->addressMask = addressMask;
}

void SensorHubSPI::select()
{
    if (!started)
        begin(*spi, true);
    spi->beginTransaction(SPISettings(clock, MSBFIRST, spiMode));
    digitalWrite(cs, LOW);
}

void SensorHubSPI::deselect()
{
    digitalWrite(cs, HIGH);
    spi->endTransaction();
}

void SensorHubSPI::sendPrefix(const uint8_t *prefix, uint8_t prefixLength, uint8_t flag)
{
    for (uint8_t i = 0; i < prefixLength; i++)
        spi->transfer(i == 0 ? (uint8_t)((prefix[0] & addressMask) | flag) : prefix[i]);
}

bool SensorHubSPI::busWrite(const uint8_t *prefix, uint8_t prefixLength, const uint8_t *data, uint8_t length)
{
    if ((prefixLength && prefix == nullptr) || (length && data == nullptr))
    {
        lastError = SH_ERR_INVALID_ARG;
        return false;
    }
    select();
    sendPrefix(prefix, prefixLength, writeOr);
    for (uint8_t i = 0; i < length; i++)
        spi->transfer(data[i]);
    deselect();
    lastError = SH_OK;
    return true;
}

bool SensorHubSPI::busRead(const uint8_t *prefix, uint8_t prefixLength, uint8_t *data, uint8_t length)
{
    if (data == nullptr || length == 0 || (prefixLength && prefix == nullptr))
    {
        lastError = SH_ERR_INVALID_ARG;
        return false;
    }
    select();
    sendPrefix(prefix, prefixLength, readOr);
    // One buffered transfer is much faster than a call per byte on 32-bit cores.
    memset(data, 0, length);
    spi->transfer(data, length);
    deselect();
    lastError = SH_OK;
    return true;
}

void SensorHubSPI::transfer(const uint8_t *tx, uint8_t *rx, uint8_t length)
{
    select();
    for (uint8_t i = 0; i < length; i++)
    {
        uint8_t in = spi->transfer(tx != nullptr ? tx[i] : (uint8_t)0);
        if (rx != nullptr)
            rx[i] = in;
    }
    deselect();
    lastError = SH_OK;
}
