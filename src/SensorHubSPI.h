#ifndef SENSOR_HUB_SPI_H
#define SENSOR_HUB_SPI_H

#include "Arduino.h"
#include <SPI.h>
#include "SensorHubBus.h"

#ifdef __cplusplus

/**
 * @class SensorHubSPI
 * @brief SPI transport with the same register interface as SensorHub (I2C).
 *
 * The class implements SensorBus, so read8(), write_reg(), update_bits(),
 * read_value() and the other register calls work exactly as they do over I2C.
 * Data is sent MSB first. Nothing is allocated on the heap.
 */
class SensorHubSPI : public SensorBus
{
public:
    /**
     * @brief Constructs an SPI sensor object. The bus is not touched here.
     * @param csPin The chip select pin of the sensor.
     * @param clock The SPI clock in Hz.
     * @param spiMode SPI_MODE0 to SPI_MODE3.
     */
    SensorHubSPI(uint8_t csPin, uint32_t clock = 1000000UL, uint8_t spiMode = SPI_MODE0);

    /**
     * @brief Starts the default SPI bus and configures the chip select pin.
     * @returns True on success.
     */
    bool begin();

    /**
     * @brief Starts communication on a specific SPI bus.
     * @param bus The SPIClass instance to use.
     * @param initBus Pass false if the sketch has already called bus.begin().
     * @returns True on success.
     */
    bool begin(SPIClass &bus, bool initBus = true);

    /** @brief Sets the SPI clock in Hz. */
    void set_clock(uint32_t clock) { this->clock = clock; }

    /** @brief Sets the SPI mode, SPI_MODE0 to SPI_MODE3. */
    void set_mode(uint8_t spiMode) { this->spiMode = spiMode; }

    /**
     * @brief Sets how the register address byte marks a read or a write.
     * The address is ANDed with addressMask, then ORed with readOr or writeOr.
     * The default (0x80, 0x00, 0x7F) suits most sensors: bit 7 set means read.
     * Examples: MAX31865 uses (0x00, 0x80), LIS3DH multi-byte uses (0xC0, 0x40, 0x3F).
     */
    void set_rw_flags(uint8_t readOr, uint8_t writeOr, uint8_t addressMask = 0x7F);

    /**
     * @brief Reads bytes without sending a register address (e.g. MAX31855).
     * @returns True on success.
     */
    bool read_raw(uint8_t *data, uint8_t length) { return xferRead(nullptr, 0, data, length); }

    /**
     * @brief Writes bytes without a register address.
     * @returns True on success.
     */
    bool write_raw(const uint8_t *data, uint8_t length) { return xferWrite(nullptr, 0, data, length); }

    /**
     * @brief Full duplex transfer in one chip select cycle.
     * @param tx Bytes to send, nullptr sends zeros.
     * @param rx Receives the bytes read, may be nullptr.
     * @param length Number of bytes to exchange.
     */
    void transfer(const uint8_t *tx, uint8_t *rx, uint8_t length);

protected:
    bool busWrite(const uint8_t *prefix, uint8_t prefixLength, const uint8_t *data, uint8_t length) override;
    bool busRead(const uint8_t *prefix, uint8_t prefixLength, uint8_t *data, uint8_t length) override;

private:
    void select();
    void deselect();
    void sendPrefix(const uint8_t *prefix, uint8_t prefixLength, uint8_t flag);

    SPIClass *spi = &SPI;
    uint32_t clock;
    uint8_t cs, spiMode;
    uint8_t readOr = 0x80, writeOr = 0x00, addressMask = 0x7F;
    bool started = false;
};

#endif // __cplusplus
#endif // SENSOR_HUB_SPI_H
