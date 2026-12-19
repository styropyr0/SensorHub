#ifndef SensorHub_H
#define SensorHub_H

#include "Arduino.h"
#include <Wire.h>
#include "SensorHubBus.h"

#ifdef __cplusplus

// ---------------------------------------------------------------------------
// I2S availability
// ---------------------------------------------------------------------------
// I2S is available on every ESP32 family chip that has an I2S peripheral.
// On arduino-esp32 3.x (ESP-IDF 5+) the current "std" driver is used, on older
// cores the legacy driver is used.
#if defined(ARDUINO_ARCH_ESP32)
#include <soc/soc_caps.h>
#include <esp_idf_version.h>
#if SOC_I2S_SUPPORTED || defined(SOC_I2S_NUM)
#define SENSORHUB_HAS_I2S 1
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
#define SENSORHUB_I2S_NEW_DRIVER 1
#include <driver/i2s_std.h>
#else
#define SENSORHUB_I2S_NEW_DRIVER 0
#include <driver/i2s.h>
#endif
#endif
#endif

#ifndef SENSORHUB_HAS_I2S
#define SENSORHUB_HAS_I2S 0
#endif

#if SENSORHUB_HAS_I2S
#define I2S_CHANNEL_LEFT 0
#define I2S_CHANNEL_RIGHT 1
#define I2S_CHANNEL_STEREO 2
#endif

// ---------------------------------------------------------------------------
// Constants
// ---------------------------------------------------------------------------

/** @brief A repeated START is sent between the register write and the read (default). */
#define SH_I2C_REPEATED_START 0
/** @brief A STOP is sent between the register write and the read. */
#define SH_I2C_STOP 1

/**
 * @brief Largest number of bytes the Wire library can move in one transaction.
 * Used as the default chunk size of i2c_read_chunked(). Override it before
 * including SensorHub.h if your core uses a different buffer size.
 */
#ifndef SENSORHUB_I2C_BUFFER
#if defined(BUFFER_LENGTH)
#define SENSORHUB_I2C_BUFFER BUFFER_LENGTH
#elif defined(I2C_BUFFER_LENGTH)
#define SENSORHUB_I2C_BUFFER I2C_BUFFER_LENGTH
#else
#define SENSORHUB_I2C_BUFFER 32
#endif
#endif

/**
 * @class SensorHub
 * @brief Core communication and data processing hub for I2C and I2S based sensors.
 *
 * The SensorHub class serves as a foundational interface for sensor communication.
 * It wraps the register access patterns sensor drivers need: single and multi-byte
 * reads and writes, big and little-endian values, bit-field updates, 16-bit register
 * addresses, command style sensors, CRC checks, bus scanning and I2C multiplexers.
 * On ESP32 chips with an I2S peripheral it can also read I2S microphones.
 *
 * The class implements SensorBus, so drivers written against SensorBus accept it.
 *
 * @author Saurav Sajeev
 */
class SensorHub : public SensorBus
{
public:
    /**
     * @brief Constructs a SensorHub object with the specified I2C address.
     * The bus is not touched here. It is started by begin(), or automatically
     * on the first transaction.
     * @param addr The I2C address of the sensor.
     */
    SensorHub(uint8_t addr);

#if SENSORHUB_HAS_I2S
    /**
     * @brief Constructs a SensorHub object with the specified I2S Configuration.
     * @param ws The word select pin of the sensor.
     * @param bclock The bit clock pin of the sensor.
     * @param data The data pin of the sensor.
     * @param samplingRate The sampling rate of the sensor.
     * @param channel I2S_CHANNEL_LEFT, I2S_CHANNEL_RIGHT or I2S_CHANNEL_STEREO.
     */
    SensorHub(uint8_t ws, uint8_t bclock, uint8_t data, uint32_t samplingRate, uint8_t channel);
#endif

    /**
     * @brief Destroys the SensorHub object and releases resources.
     */
    ~SensorHub();

    // ----------------------------------------------------------------- setup

    /**
     * @brief Starts the bus. For an I2C object this starts Wire, for an I2S
     * object this installs the I2S driver.
     * @returns True on success.
     */
    bool begin();

    /**
     * @brief Starts communication on a specific I2C bus, e.g. Wire1.
     * @param bus The TwoWire instance to use.
     * @param initBus Pass false if the sketch has already called bus.begin()
     *                and its pin and clock settings must be left alone.
     * @returns True on success.
     */
    bool begin(TwoWire &bus, bool initBus = true);

#if defined(ARDUINO_ARCH_ESP32) || defined(ARDUINO_ARCH_ESP8266)
    /**
     * @brief Starts communication on a specific I2C bus with custom pins.
     * @param bus The TwoWire instance to use.
     * @param sda The SDA pin.
     * @param scl The SCL pin.
     * @param frequency Bus clock in Hz, 0 keeps the default.
     * @returns True on success.
     */
    bool begin(TwoWire &bus, int sda, int scl, uint32_t frequency = 0);
#endif

    /**
     * @brief Sets the I2C bus clock.
     * @param frequency Clock in Hz, e.g. 100000 or 400000.
     */
    void set_i2c_clock(uint32_t frequency);

    /**
     * @brief Sets the I2C bus timeout, on cores that support it.
     * @param timeoutMs Timeout in milliseconds.
     */
    void set_i2c_timeout(uint16_t timeoutMs);

    /**
     * @brief Sets the I2C communication mode.
     * @param mode SH_I2C_REPEATED_START (default) or SH_I2C_STOP. Selects what
     *             is sent between writing the register address and reading.
     */
    void set_i2c_mode(uint8_t mode);

    /**
     * @brief Sets how many times a failed transaction is repeated.
     * @param retries Number of extra attempts, 0 by default.
     */
    void set_retries(uint8_t retries);

    /**
     * @brief Changes the I2C address of the sensor.
     * @param addr The new I2C address.
     */
    void set_address(uint8_t addr);

    /**
     * @returns The I2C address of the sensor.
     */
    uint8_t get_address() const;

    /**
     * @brief Routes every transaction through a TCA9548A style I2C multiplexer.
     * The channel is selected before each transaction.
     * @param muxAddr The multiplexer address (0x70 to 0x77), 0 disables it.
     * @param channel The multiplexer channel, 0 to 7.
     */
    void set_i2c_mux(uint8_t muxAddr, uint8_t channel);

    // ---------------------------------------------------------------- writes

    /**
     * @brief Writes a byte of data to a specified register.
     * @param reg The register address to write to.
     * @param data The byte of data to write.
     * @returns True if the device acknowledged the write.
     */
    bool i2c_execute(uint8_t reg, uint8_t data);

    /**
     * @brief Writes 16 bits of data to a specified register, high byte first.
     * @param reg The register address to write to.
     * @param data The 16bits of data to write.
     * @returns True if the device acknowledged the write.
     */
    bool i2c_execute_16bit(uint8_t reg, uint16_t data);

    /**
     * @brief Writes 16 bits of data to a specified register, low byte first.
     * @param reg The register address to write to.
     * @param data The 16bits of data to write.
     * @returns True if the device acknowledged the write.
     */
    bool i2c_execute_16bit_LE(uint8_t reg, uint16_t data);

    /**
     * @brief Writes several bytes starting at a specified register.
     * @param reg The register address to write to.
     * @param data The bytes to write.
     * @param length Number of bytes to write.
     * @returns True if the device acknowledged the write.
     */
    bool i2c_write(uint8_t reg, const uint8_t *data, uint8_t length);

    /**
     * @brief Writes several bytes to a 16-bit register address (high byte first).
     * @param reg The 16-bit register address to write to.
     * @param data The bytes to write.
     * @param length Number of bytes to write.
     * @returns True if the device acknowledged the write.
     */
    bool i2c_write_reg16(uint16_t reg, const uint8_t *data, uint8_t length);

    /**
     * @brief Writes bytes to the device without a register address.
     * @param data The bytes to write.
     * @param length Number of bytes to write.
     * @param stop Send a STOP afterwards, false keeps the bus for a repeated START.
     * @returns True if the device acknowledged the write.
     */
    bool i2c_write_raw(const uint8_t *data, uint8_t length, bool stop = true);

    /**
     * @brief Sends a 16-bit command, high byte first (Sensirion style sensors).
     * @param command The command to send.
     * @returns True if the device acknowledged the command.
     */
    bool i2c_command(uint16_t command);

    // ----------------------------------------------------------------- reads

    /**
     * @brief Reads one or more bytes from a specified register.
     * @param reg The register address to read from.
     * @param data Pointer to store the read data.
     * @param length Number of bytes to read.
     * @returns True if the read operation was successful, false otherwise.
     */
    bool i2c_readByte(uint8_t reg, uint8_t *const data, uint8_t length);

    /**
     * @brief Reads one or more signed bytes from a specified register.
     * @param reg The register address to read from.
     * @param data Pointer to store the read data.
     * @param length Number of bytes to read.
     * @returns True if the read operation was successful, false otherwise.
     */
    bool i2c_readByte(uint8_t reg, int8_t *const data, uint8_t length);

    /**
     * @brief Reads one or more bytes from a 16-bit register address.
     * @param reg The 16-bit register address to read from (sent high byte first).
     * @param data Pointer to store the read data.
     * @param length Number of bytes to read.
     * @returns True if the read operation was successful, false otherwise.
     */
    bool i2c_read_reg16(uint16_t reg, uint8_t *const data, uint8_t length);

    /**
     * @brief Reads bytes from the device without sending a register address.
     * @param data Pointer to store the read data.
     * @param length Number of bytes to read.
     * @returns True if the read operation was successful, false otherwise.
     */
    bool i2c_read_raw(uint8_t *const data, uint8_t length);

    /**
     * @brief Sends a 16-bit command, waits, then reads the response.
     * @param command The command to send (high byte first).
     * @param data Pointer to store the response.
     * @param length Number of bytes to read.
     * @param delayMs Time to wait between the command and the read.
     * @returns True if the operation was successful, false otherwise.
     */
    bool i2c_command_read(uint16_t command, uint8_t *const data, uint8_t length, uint16_t delayMs = 0);

    /**
     * @brief Reads a block larger than the Wire buffer by splitting it into
     * several transactions. The device must auto-increment its register address,
     * so this is not suitable for FIFO registers.
     * @param reg The register address to start reading from.
     * @param data Pointer to store the read data.
     * @param length Number of bytes to read.
     * @param chunk Bytes per transaction, defaults to SENSORHUB_I2C_BUFFER.
     * @returns True if the read operation was successful, false otherwise.
     */
    bool i2c_read_chunked(uint8_t reg, uint8_t *const data, uint16_t length, uint8_t chunk = 0);

    /**
     * @brief Reads a little-endian multi-bit value from a specified register.
     * @tparam T The data type to read (e.g., uint16_t, uint32_t).
     * @param reg The register address to read from.
     * @param data Pointer to store the read data.
     * @param length Number of bits to read.
     * @returns True if the read operation was successful, false otherwise.
     */
    template <typename T>
    bool i2c_read_Xbit_LE(uint8_t reg, T *const data, uint8_t length) { return read_value(reg, data, length, true); }

    /**
     * @brief Reads a big-endian multi-bit value from a specified register.
     * @tparam T The data type to read (e.g., uint16_t, uint32_t).
     * @param reg The register address to read from.
     * @param data Pointer to store the read data.
     * @param length Number of bits to read.
     * @returns True if the read operation was successful, false otherwise.
     */
    template <typename T>
    bool i2c_read_Xbit(uint8_t reg, T *const data, uint8_t length) { return read_value(reg, data, length, false); }

    // ------------------------------------------------------------ bit fields

    /**
     * @brief Sets the bits of a register that are set in the mask.
     * @param reg The register address.
     * @param mask The bits to set.
     * @returns True if the operation was successful, false otherwise.
     */
    bool i2c_set_bits(uint8_t reg, uint8_t mask) { return set_bits(reg, mask); }

    /**
     * @brief Clears the bits of a register that are set in the mask.
     * @param reg The register address.
     * @param mask The bits to clear.
     * @returns True if the operation was successful, false otherwise.
     */
    bool i2c_clear_bits(uint8_t reg, uint8_t mask) { return clear_bits(reg, mask); }

    /**
     * @brief Replaces the masked bits of a register, leaving the others unchanged.
     * @param reg The register address.
     * @param mask The bits to replace.
     * @param value The new bits, already shifted into position.
     * @returns True if the operation was successful, false otherwise.
     */
    bool i2c_update_bits(uint8_t reg, uint8_t mask, uint8_t value) { return update_bits(reg, mask, value); }

    /**
     * @brief Reads the masked bits of a register.
     * @param reg The register address.
     * @param mask The bits to read.
     * @param value Receives the register value ANDed with the mask.
     * @returns True if the operation was successful, false otherwise.
     */
    bool i2c_read_bits(uint8_t reg, uint8_t mask, uint8_t *const value) { return read_bits(reg, mask, value); }

    /**
     * @brief Polls a register until its masked bits equal a value.
     * @param reg The register address.
     * @param mask The bits to compare.
     * @param value The expected bits, already shifted into position.
     * @param timeoutMs How long to wait.
     * @param pollMs Delay between polls.
     * @returns True once the bits match, false on timeout or bus error.
     */
    bool i2c_wait_for_bits(uint8_t reg, uint8_t mask, uint8_t value, uint32_t timeoutMs, uint16_t pollMs = 1)
    {
        return wait_for_bits(reg, mask, value, timeoutMs, pollMs);
    }

    // ------------------------------------------------------------------- bus

    /**
     * @brief Checks if the sensor is connected over I2C.
     * @returns True if the sensor is detected, false otherwise.
     */
    bool is_sensor_connected();

    /**
     * @brief Scans the bus for devices in the address range 0x08 to 0x77.
     * @param found Array that receives the addresses, may be nullptr.
     * @param maxCount Size of the array.
     * @returns The number of devices on the bus, which may exceed maxCount.
     */
    uint8_t i2c_scan(uint8_t *found, uint8_t maxCount);

    /**
     * @brief Begins an I2C transmission to a specified register.
     * @param reg The register address to begin transmission to.
     * @returns True if the device acknowledged the register address.
     */
    bool startTransmission(uint8_t reg);

    // sign_extend(), crc8() and crc16() are inherited from SensorBus.

#if SENSORHUB_HAS_I2S
    // ------------------------------------------------------------------- I2S

    /**
     * @brief Sets the sample width. Call before begin().
     * @param bits 16 or 32 (default). Use 32 for 24-bit microphones such as
     *             the INMP441, together with set_i2s_shift(8).
     * @returns True if the width is supported.
     */
    bool set_i2s_bits(uint8_t bits);

    /**
     * @brief Selects the I2S peripheral. Call before begin().
     * @param port The I2S port number, 0 by default.
     */
    void set_i2s_port(uint8_t port);

    /**
     * @brief Sets how far each sample is shifted right when it is read.
     * @param shift Number of bits, 0 by default.
     */
    void set_i2s_shift(uint8_t shift);

    /**
     * @brief Installs and starts the I2S driver in master receive mode.
     * @returns True on success.
     */
    bool i2s_begin();

    /**
     * @brief Stops and removes the I2S driver.
     */
    void i2s_end();

    /**
     * @brief Reads raw bytes from the I2S sensor.
     * @param buffer Destination buffer.
     * @param bytes Number of bytes to read.
     * @param timeoutMs How long to wait for the data.
     * @returns The number of bytes read.
     */
    size_t i2s_read_bytes(void *buffer, size_t bytes, uint32_t timeoutMs = 1000);

    /**
     * @brief Reads samples from the I2S sensor. In stereo mode the samples are
     * interleaved, left first.
     * @param samples Destination buffer.
     * @param count Number of samples to read.
     * @param timeoutMs How long to wait for the data.
     * @returns The number of samples read.
     */
    size_t i2s_read_samples(int32_t *samples, size_t count, uint32_t timeoutMs = 1000);

    /**
     * @brief Measures the signal level over a number of samples. The DC offset
     * is removed first.
     * @param count Number of samples to measure.
     * @param peak Optional, receives the largest deviation from the average.
     * @param timeoutMs How long to wait for the data.
     * @returns The RMS level in sample units, or a negative value on failure.
     */
    float i2s_read_rms(size_t count = 256, int32_t *peak = nullptr, uint32_t timeoutMs = 1000);
#endif

protected:
    bool busWrite(const uint8_t *prefix, uint8_t prefixLength, const uint8_t *data, uint8_t length) override;
    bool busRead(const uint8_t *prefix, uint8_t prefixLength, uint8_t *data, uint8_t length) override;

private:
    enum : uint8_t
    {
        BUS_I2C = 1,
        BUS_I2S = 2
    };

    bool prepareI2C();
    bool writeBytes(const uint8_t *prefix, uint8_t prefixLength, const uint8_t *data, uint8_t length, bool stop);
    bool readBytes(const uint8_t *prefix, uint8_t prefixLength, uint8_t *data, uint8_t length);

    uint8_t mode = 0;

    // I2C
    TwoWire *wire = &Wire;
    uint8_t ADDR = 0x00;
    uint8_t i2cMode = SH_I2C_REPEATED_START;
    uint8_t retries = 0;
    uint8_t muxAddr = 0, muxChannel = 0;
    bool started = false;

    // I2S
    uint32_t samplingRate = 0;
    uint8_t ws = 0, bclock = 0, data = 0;
    uint8_t channel = 0, i2sBits = 32, i2sPort = 0, i2sShift = 0;
    void *i2sHandle = nullptr;
};

#include "SensorHubTemplates.h"

#endif // __cplusplus
#endif // SensorHub_H
