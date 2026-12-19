#ifndef SENSOR_HUB_ONEWIRE_H
#define SENSOR_HUB_ONEWIRE_H

#include "Arduino.h"
#include "SensorHubBus.h"

#ifdef __cplusplus

/**
 * @class SensorHubOneWire
 * @brief 1-Wire master for sensors such as the DS18B20.
 *
 * The bus is bit-banged on one pin with an external 4.7k pull-up to VCC.
 * On AVR the port registers are driven directly, on ESP32 and ESP8266 the pin
 * runs in open-drain mode, so time slots stay within the 1-Wire limits.
 * Interrupts are disabled only for the length of one time slot.
 * Parasite powered devices are not supported.
 */
class SensorHubOneWire
{
public:
    /**
     * @brief Constructs a 1-Wire bus on a pin. The pin is not touched here.
     * @param pin The data pin.
     */
    explicit SensorHubOneWire(uint8_t pin);

    /** @brief Configures the pin. Call once in setup(). */
    void begin();

    /**
     * @brief Sends a reset pulse.
     * @returns True if at least one device answered with a presence pulse.
     */
    bool reset();

    /** @brief Writes one bit. */
    void write_bit(bool bit);

    /** @brief Reads one bit. */
    bool read_bit();

    /** @brief Writes one byte, least significant bit first. */
    void write(uint8_t value);

    /** @brief Reads one byte. */
    uint8_t read();

    /** @brief Writes several bytes. */
    void write_bytes(const uint8_t *data, uint8_t length);

    /** @brief Reads several bytes. */
    void read_bytes(uint8_t *data, uint8_t length);

    /** @brief Addresses one device by its 8-byte ROM code (MATCH ROM). */
    void select(const uint8_t rom[8]);

    /** @brief Addresses every device on the bus (SKIP ROM). */
    void skip();

    /** @brief Restarts the device search from the first device. */
    void search_reset();

    /**
     * @brief Finds the next device on the bus.
     * @param rom Receives the 8-byte ROM code.
     * @returns True if a device was found, false when there are no more.
     */
    bool search(uint8_t rom[8]);

    /**
     * @brief Dallas/Maxim CRC-8 used by ROM codes and scratchpads.
     * Computed bit by bit, no lookup table is stored.
     */
    static uint8_t crc8(const uint8_t *data, uint8_t length);

    /**
     * @brief Starts a DS18B20 temperature conversion. It takes up to 750 ms,
     * the sketch is free to do other work meanwhile.
     * @param rom The device to address, nullptr addresses every device.
     * @returns True if a device is present.
     */
    bool ds18b20_start(const uint8_t *rom = nullptr);

    /**
     * @brief Reads the result of a DS18B20 conversion and checks its CRC.
     * @param rom The device to read, nullptr if it is the only one on the bus.
     * @param raw Receives the temperature in 1/16 degree Celsius.
     * @returns True if the reading is valid.
     */
    bool ds18b20_read(const uint8_t *rom, int16_t *raw);

    /** @brief Converts a raw DS18B20 reading to degrees Celsius. */
    static float ds18b20_celsius(int16_t raw) { return raw * 0.0625f; }

    /** @returns The result of the most recent operation as a SensorHubError. */
    uint8_t last_error() const { return lastError; }

private:
    inline void driveLow();
    inline void release();
    inline bool sample();

    uint8_t pin;
    uint8_t lastError = SH_OK;

    // Search state
    uint8_t searchRom[8];
    uint8_t lastDiscrepancy = 0;
    bool lastDevice = false;

#if defined(__AVR__)
    volatile uint8_t *modeRegister = nullptr, *outRegister = nullptr, *inRegister = nullptr;
    uint8_t bitMask = 0;
#endif
};

#endif // __cplusplus
#endif // SENSOR_HUB_ONEWIRE_H
