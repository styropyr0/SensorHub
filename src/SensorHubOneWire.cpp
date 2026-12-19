#include "SensorHubOneWire.h"

SensorHubOneWire::SensorHubOneWire(uint8_t pin) : pin(pin)
{
    search_reset();
}

// ---------------------------------------------------------------- pin access
// The line is only ever driven low or released, the pull-up makes it high.

#if defined(__AVR__)

void SensorHubOneWire::begin()
{
    uint8_t port = digitalPinToPort(pin);
    bitMask = digitalPinToBitMask(pin);
    modeRegister = (volatile uint8_t *)portModeRegister(port);
    outRegister = (volatile uint8_t *)portOutputRegister(port);
    inRegister = (volatile uint8_t *)portInputRegister(port);
    noInterrupts();
    *modeRegister &= ~bitMask; // Input
    *outRegister &= ~bitMask;  // Output latch low, no pull-up
    interrupts();
}

inline void SensorHubOneWire::driveLow() { *modeRegister |= bitMask; }
inline void SensorHubOneWire::release() { *modeRegister &= ~bitMask; }
inline bool SensorHubOneWire::sample() { return (*inRegister & bitMask) != 0; }

#elif defined(OUTPUT_OPEN_DRAIN)

void SensorHubOneWire::begin()
{
    digitalWrite(pin, HIGH);
    pinMode(pin, OUTPUT_OPEN_DRAIN);
    digitalWrite(pin, HIGH);
}

inline void SensorHubOneWire::driveLow() { digitalWrite(pin, LOW); }
inline void SensorHubOneWire::release() { digitalWrite(pin, HIGH); }
inline bool SensorHubOneWire::sample() { return digitalRead(pin) != 0; }

#else

void SensorHubOneWire::begin()
{
    pinMode(pin, INPUT);
}

inline void SensorHubOneWire::driveLow()
{
    digitalWrite(pin, LOW);
    pinMode(pin, OUTPUT);
}
inline void SensorHubOneWire::release() { pinMode(pin, INPUT); }
inline bool SensorHubOneWire::sample() { return digitalRead(pin) != 0; }

#endif

// ----------------------------------------------------------------- bit level

bool SensorHubOneWire::reset()
{
    release();
    // Wait for the line to go high, it stays low if the bus is shorted.
    uint8_t tries = 125;
    while (!sample())
    {
        if (--tries == 0)
        {
            lastError = SH_ERR_OTHER;
            return false;
        }
        delayMicroseconds(2);
    }

    noInterrupts();
    driveLow();
    interrupts();
    delayMicroseconds(480);
    noInterrupts();
    release();
    delayMicroseconds(70);
    bool present = !sample();
    interrupts();
    delayMicroseconds(410);

    lastError = present ? SH_OK : SH_ERR_NACK_ADDR;
    return present;
}

void SensorHubOneWire::write_bit(bool bit)
{
    noInterrupts();
    driveLow();
    if (bit)
    {
        delayMicroseconds(6);
        release();
        interrupts();
        delayMicroseconds(64);
    }
    else
    {
        delayMicroseconds(60);
        release();
        interrupts();
        delayMicroseconds(10);
    }
}

bool SensorHubOneWire::read_bit()
{
    noInterrupts();
    driveLow();
    delayMicroseconds(3);
    release();
    delayMicroseconds(9);
    bool bit = sample();
    interrupts();
    delayMicroseconds(55);
    return bit;
}

// ---------------------------------------------------------------- byte level

void SensorHubOneWire::write(uint8_t value)
{
    for (uint8_t mask = 1; mask; mask <<= 1)
        write_bit((value & mask) != 0);
}

uint8_t SensorHubOneWire::read()
{
    uint8_t value = 0;
    for (uint8_t mask = 1; mask; mask <<= 1)
        if (read_bit())
            value |= mask;
    return value;
}

void SensorHubOneWire::write_bytes(const uint8_t *data, uint8_t length)
{
    for (uint8_t i = 0; i < length; i++)
        write(data[i]);
}

void SensorHubOneWire::read_bytes(uint8_t *data, uint8_t length)
{
    for (uint8_t i = 0; i < length; i++)
        data[i] = read();
}

void SensorHubOneWire::select(const uint8_t rom[8])
{
    write(0x55); // MATCH ROM
    write_bytes(rom, 8);
}

void SensorHubOneWire::skip()
{
    write(0xCC); // SKIP ROM
}

// -------------------------------------------------------------------- search

void SensorHubOneWire::search_reset()
{
    lastDiscrepancy = 0;
    lastDevice = false;
    memset(searchRom, 0, sizeof(searchRom));
}

bool SensorHubOneWire::search(uint8_t rom[8])
{
    if (lastDevice || !reset())
    {
        search_reset();
        return false;
    }

    uint8_t lastZero = 0;
    write(0xF0); // SEARCH ROM

    for (uint8_t bitNumber = 1; bitNumber <= 64; bitNumber++)
    {
        uint8_t index = (bitNumber - 1) >> 3;
        uint8_t mask = (uint8_t)(1 << ((bitNumber - 1) & 7));
        bool idBit = read_bit();
        bool complementBit = read_bit();
        bool direction;

        if (idBit && complementBit)
        {
            // No device answered
            search_reset();
            lastError = SH_ERR_NACK_ADDR;
            return false;
        }
        if (idBit != complementBit)
        {
            direction = idBit; // Every remaining device has the same bit
        }
        else
        {
            // Devices disagree, pick a branch
            if (bitNumber < lastDiscrepancy)
                direction = (searchRom[index] & mask) != 0;
            else
                direction = bitNumber == lastDiscrepancy;
            if (!direction)
                lastZero = bitNumber;
        }

        if (direction)
            searchRom[index] |= mask;
        else
            searchRom[index] &= ~mask;
        write_bit(direction);
    }

    lastDiscrepancy = lastZero;
    if (lastDiscrepancy == 0)
        lastDevice = true;

    if (crc8(searchRom, 7) != searchRom[7])
    {
        search_reset();
        lastError = SH_ERR_CHECKSUM;
        return false;
    }
    memcpy(rom, searchRom, 8);
    lastError = SH_OK;
    return true;
}

uint8_t SensorHubOneWire::crc8(const uint8_t *data, uint8_t length)
{
    uint8_t crc = 0;
    for (uint8_t i = 0; i < length; i++)
    {
        uint8_t in = data[i];
        for (uint8_t bit = 0; bit < 8; bit++)
        {
            bool mix = (crc ^ in) & 0x01;
            crc >>= 1;
            if (mix)
                crc ^= 0x8C;
            in >>= 1;
        }
    }
    return crc;
}

// ------------------------------------------------------------------- DS18B20

bool SensorHubOneWire::ds18b20_start(const uint8_t *rom)
{
    if (!reset())
        return false;
    if (rom != nullptr)
        select(rom);
    else
        skip();
    write(0x44); // CONVERT T
    return true;
}

bool SensorHubOneWire::ds18b20_read(const uint8_t *rom, int16_t *raw)
{
    if (raw == nullptr)
    {
        lastError = SH_ERR_INVALID_ARG;
        return false;
    }
    if (!reset())
        return false;
    if (rom != nullptr)
        select(rom);
    else
        skip();
    write(0xBE); // READ SCRATCHPAD

    uint8_t scratchpad[9];
    read_bytes(scratchpad, 9);
    if (crc8(scratchpad, 8) != scratchpad[8])
    {
        lastError = SH_ERR_CHECKSUM;
        return false;
    }
    *raw = (int16_t)(((uint16_t)scratchpad[1] << 8) | scratchpad[0]);
    lastError = SH_OK;
    return true;
}
