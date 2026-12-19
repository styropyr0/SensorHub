#ifndef SENSOR_HUB_UART_H
#define SENSOR_HUB_UART_H

#include "Arduino.h"
#include "SensorHubBus.h"

#ifdef __cplusplus

/**
 * @class SensorHubUART
 * @brief Framed serial sensors: PMS5003, MH-Z19, GPS modules and similar.
 *
 * Works on any Stream (HardwareSerial, SoftwareSerial). The sketch calls
 * begin() on the port itself with the baud rate the sensor needs.
 * Frames are assembled straight into the caller's buffer, nothing is copied
 * or allocated. The poll functions never block.
 */
class SensorHubUART
{
public:
    /**
     * @brief Constructs a framed UART reader.
     * @param port The serial port the sensor is connected to.
     */
    explicit SensorHubUART(Stream &port);

    /** @brief Sets how long the blocking calls wait, 1000 ms by default. */
    void set_timeout(uint16_t timeoutMs) { timeout = timeoutMs; }

    /** @brief Discards everything waiting in the receive buffer. */
    void flush_input();

    /** @brief Sends bytes to the sensor. */
    size_t write(const uint8_t *data, uint8_t length);

    /**
     * @brief Non-blocking: collects a fixed length frame that starts with a header.
     * Call it from loop() with the same arguments until it returns true.
     * @param header The bytes every frame starts with.
     * @param headerLength Number of header bytes.
     * @param frame Receives the complete frame, header included.
     * @param frameLength Total frame length in bytes.
     * @returns True when a complete frame is in the buffer.
     */
    bool poll_frame(const uint8_t *header, uint8_t headerLength, uint8_t *frame, uint8_t frameLength);

    /**
     * @brief Blocking version of poll_frame(), waits up to the timeout.
     * @returns True when a complete frame was received.
     */
    bool read_frame(const uint8_t *header, uint8_t headerLength, uint8_t *frame, uint8_t frameLength);

    /**
     * @brief Sends a command and waits for the framed response.
     * @returns True when a complete frame was received.
     */
    bool request(const uint8_t *command, uint8_t commandLength,
                 const uint8_t *header, uint8_t headerLength, uint8_t *frame, uint8_t frameLength);

    /**
     * @brief Non-blocking: collects a text line such as an NMEA sentence.
     * Carriage returns are dropped and the line is null terminated.
     * @param line Receives the line.
     * @param size Size of the buffer, longer lines are cut.
     * @param terminator The character that ends a line.
     * @returns True when a complete line is in the buffer.
     */
    bool poll_line(char *line, uint8_t size, char terminator = '\n');

    /** @brief 8-bit sum of the bytes. */
    static uint8_t sum8(const uint8_t *data, uint8_t length);

    /** @brief 16-bit sum of the bytes (PMS5003 style). */
    static uint16_t sum16(const uint8_t *data, uint8_t length);

    /** @brief XOR of the bytes. */
    static uint8_t xor8(const uint8_t *data, uint8_t length);

    /** @brief MH-Z19 checksum of a 9-byte frame: negated sum of bytes 1 to 7. */
    static uint8_t mhz19_checksum(const uint8_t *frame);

    /** @brief Checks the checksum of an NMEA sentence ("$...*hh"). */
    static bool nmea_valid(const char *line);

    /** @returns The result of the most recent operation as a SensorHubError. */
    uint8_t last_error() const { return lastError; }

private:
    Stream *port;
    uint16_t timeout = 1000;
    uint8_t position = 0;
    uint8_t lastError = SH_OK;
};

#endif // __cplusplus
#endif // SENSOR_HUB_UART_H
