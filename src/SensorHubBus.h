#ifndef SENSOR_HUB_BUS_H
#define SENSOR_HUB_BUS_H

#include "Arduino.h"

#ifdef __cplusplus

/**
 * @brief Result of the most recent operation, see last_error().
 * Values 1 to 5 match the codes returned by Wire.endTransmission().
 */
enum SensorHubError : uint8_t
{
    SH_OK = 0,                ///< Success.
    SH_ERR_DATA_TOO_LONG = 1, ///< Data does not fit in the transmit buffer.
    SH_ERR_NACK_ADDR = 2,     ///< No device answered.
    SH_ERR_NACK_DATA = 3,     ///< The device rejected a data byte.
    SH_ERR_OTHER = 4,         ///< Other bus error.
    SH_ERR_TIMEOUT = 5,       ///< The bus or the operation timed out.
    SH_ERR_SHORT_READ = 6,    ///< The device returned fewer bytes than requested.
    SH_ERR_INVALID_ARG = 7,   ///< An argument was out of range.
    SH_ERR_WRONG_MODE = 8,    ///< The call does not match the mode of the object.
    SH_ERR_I2S = 9,           ///< The I2S driver reported an error.
    SH_ERR_CHECKSUM = 10      ///< The received data failed its checksum.
};

/**
 * @class SensorBus
 * @brief Common register interface shared by every register based transport.
 *
 * SensorHub (I2C) and SensorHubSPI both derive from this class. A sensor driver
 * that takes a SensorBus reference works over either bus without changes.
 * A transport only implements the two transfer functions, everything else is
 * built on top of them here.
 */
class SensorBus
{
public:
    /**
     * @returns The result of the most recent operation as a SensorHubError.
     */
    uint8_t last_error() const { return lastError; }

    /**
     * @brief Prints every transaction to a stream, e.g. Serial.
     * @param stream The stream to print to, nullptr turns logging off.
     */
    void set_debug(Stream *stream)
    {
#ifndef SENSORHUB_NO_DEBUG
        debug = stream;
#else
        (void)stream;
#endif
    }

    /** @brief Writes several bytes starting at a register. */
    bool write_reg(uint8_t reg, const uint8_t *data, uint8_t length) { return xferWrite(&reg, 1, data, length); }

    /** @brief Writes one byte to a register. */
    bool write8(uint8_t reg, uint8_t value) { return xferWrite(&reg, 1, &value, 1); }

    /** @brief Writes 16 bits to a register, high byte first unless littleEndian is set. */
    bool write16(uint8_t reg, uint16_t value, bool littleEndian = false);

    /** @brief Reads several bytes starting at a register. */
    bool read_reg(uint8_t reg, uint8_t *data, uint8_t length) { return xferRead(&reg, 1, data, length); }

    /** @brief Reads one byte from a register. */
    bool read8(uint8_t reg, uint8_t *value) { return xferRead(&reg, 1, value, 1); }

    /**
     * @brief Reads a value of any bit width from a register.
     * When the width is not a multiple of 8 the value is taken from the whole
     * bytes and shifted right, which suits left-aligned sensor data.
     * @tparam T The data type to read into (e.g., uint16_t, int32_t).
     * @param reg The register address to read from.
     * @param data Pointer to store the value.
     * @param bits Number of bits to read.
     * @param littleEndian True if the low byte comes first.
     * @returns True if the read operation was successful, false otherwise.
     */
    template <typename T>
    bool read_value(uint8_t reg, T *data, uint8_t bits, bool littleEndian = false);

    /** @brief Sets the bits of a register that are set in the mask. */
    bool set_bits(uint8_t reg, uint8_t mask) { return update_bits(reg, mask, mask); }

    /** @brief Clears the bits of a register that are set in the mask. */
    bool clear_bits(uint8_t reg, uint8_t mask) { return update_bits(reg, mask, 0); }

    /** @brief Replaces the masked bits of a register, value is already shifted into position. */
    bool update_bits(uint8_t reg, uint8_t mask, uint8_t value);

    /** @brief Reads the masked bits of a register. */
    bool read_bits(uint8_t reg, uint8_t mask, uint8_t *value);

    /**
     * @brief Polls a register until its masked bits equal a value.
     * @returns True once the bits match, false on timeout or bus error.
     */
    bool wait_for_bits(uint8_t reg, uint8_t mask, uint8_t value, uint32_t timeoutMs, uint16_t pollMs = 1);

    /**
     * @brief Converts a two's complement value of any width to int32_t.
     * @param value The raw value.
     * @param bits The width of the value in bits, e.g. 12 or 20.
     */
    static int32_t sign_extend(uint32_t value, uint8_t bits);

    /** @brief CRC-8, MSB first. The defaults match Sensirion sensors. */
    static uint8_t crc8(const uint8_t *data, size_t length, uint8_t polynomial = 0x31, uint8_t init = 0xFF);

    /** @brief CRC-16, MSB first. The defaults are CRC-16/CCITT-FALSE. */
    static uint16_t crc16(const uint8_t *data, size_t length, uint16_t polynomial = 0x1021, uint16_t init = 0xFFFF);

protected:
    SensorBus() {}
    ~SensorBus() {}

    /** @brief Sends the prefix (register address) followed by the data. */
    virtual bool busWrite(const uint8_t *prefix, uint8_t prefixLength, const uint8_t *data, uint8_t length) = 0;

    /** @brief Sends the prefix (register address), then reads the data. */
    virtual bool busRead(const uint8_t *prefix, uint8_t prefixLength, uint8_t *data, uint8_t length) = 0;

    bool xferWrite(const uint8_t *prefix, uint8_t prefixLength, const uint8_t *data, uint8_t length);
    bool xferRead(const uint8_t *prefix, uint8_t prefixLength, uint8_t *data, uint8_t length);
    void logTransfer(char direction, const uint8_t *prefix, uint8_t prefixLength, const uint8_t *data, uint8_t length, bool ok);

    template <typename A>
    static A assemble(const uint8_t *bytes, uint8_t count, bool littleEndian)
    {
        A value = 0;
        for (uint8_t i = 0; i < count; i++)
            value |= (A)bytes[i] << (8 * (littleEndian ? i : (count - 1 - i)));
        return value;
    }

    uint8_t lastError = SH_OK;
#ifndef SENSORHUB_NO_DEBUG
    Stream *debug = nullptr;
#endif
};

template <typename T>
bool SensorBus::read_value(uint8_t reg, T *data, uint8_t bits, bool littleEndian)
{
    uint8_t count = (bits + 7) / 8;
    uint8_t bytes[8];
    if (data == nullptr || count == 0 || count > sizeof(T) || count > sizeof(bytes))
    {
        lastError = SH_ERR_INVALID_ARG;
        return false;
    }
    if (!xferRead(&reg, 1, bytes, count))
        return false;

    // 32-bit assembly unless the type needs more, 64-bit maths is slow on 8-bit MCUs.
    T value = sizeof(T) > 4 ? (T)assemble<uint64_t>(bytes, count, littleEndian)
                            : (T)assemble<uint32_t>(bytes, count, littleEndian);
    if (bits % 8)
        value >>= (8 - bits % 8);

    *data = value;
    return true;
}

#endif // __cplusplus
#endif // SENSOR_HUB_BUS_H
