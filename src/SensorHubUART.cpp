#include "SensorHubUART.h"

SensorHubUART::SensorHubUART(Stream &port) : port(&port)
{
}

void SensorHubUART::flush_input()
{
    while (port->available())
        port->read();
    position = 0;
}

size_t SensorHubUART::write(const uint8_t *data, uint8_t length)
{
    return port->write(data, length);
}

bool SensorHubUART::poll_frame(const uint8_t *header, uint8_t headerLength, uint8_t *frame, uint8_t frameLength)
{
    if (frame == nullptr || frameLength == 0 || headerLength > frameLength || (headerLength && header == nullptr))
    {
        lastError = SH_ERR_INVALID_ARG;
        return false;
    }

    while (port->available())
    {
        uint8_t value = (uint8_t)port->read();

        if (position < headerLength && value != header[position])
        {
            // Out of step with the stream, start again at this byte if it could open a frame.
            position = 0;
            if (value != header[0])
                continue;
        }

        frame[position++] = value;
        if (position >= frameLength)
        {
            position = 0;
            lastError = SH_OK;
            return true;
        }
    }
    return false;
}

bool SensorHubUART::read_frame(const uint8_t *header, uint8_t headerLength, uint8_t *frame, uint8_t frameLength)
{
    uint32_t start = millis();
    position = 0;
    lastError = SH_OK;
    do
    {
        if (poll_frame(header, headerLength, frame, frameLength))
            return true;
        if (lastError == SH_ERR_INVALID_ARG)
            return false;
        yield();
    } while (millis() - start < timeout);

    position = 0;
    lastError = SH_ERR_TIMEOUT;
    return false;
}

bool SensorHubUART::request(const uint8_t *command, uint8_t commandLength,
                            const uint8_t *header, uint8_t headerLength, uint8_t *frame, uint8_t frameLength)
{
    flush_input();
    if (commandLength)
        port->write(command, commandLength);
    return read_frame(header, headerLength, frame, frameLength);
}

bool SensorHubUART::poll_line(char *line, uint8_t size, char terminator)
{
    if (line == nullptr || size < 2)
    {
        lastError = SH_ERR_INVALID_ARG;
        return false;
    }

    while (port->available())
    {
        char value = (char)port->read();
        if (value == terminator)
        {
            line[position] = '\0';
            position = 0;
            lastError = SH_OK;
            return true;
        }
        if (value == '\r')
            continue;
        if (position < size - 1)
            line[position++] = value;
    }
    return false;
}

uint8_t SensorHubUART::sum8(const uint8_t *data, uint8_t length)
{
    uint8_t sum = 0;
    for (uint8_t i = 0; i < length; i++)
        sum += data[i];
    return sum;
}

uint16_t SensorHubUART::sum16(const uint8_t *data, uint8_t length)
{
    uint16_t sum = 0;
    for (uint8_t i = 0; i < length; i++)
        sum += data[i];
    return sum;
}

uint8_t SensorHubUART::xor8(const uint8_t *data, uint8_t length)
{
    uint8_t value = 0;
    for (uint8_t i = 0; i < length; i++)
        value ^= data[i];
    return value;
}

uint8_t SensorHubUART::mhz19_checksum(const uint8_t *frame)
{
    return (uint8_t)(0xFF - sum8(frame + 1, 7) + 1);
}

static int8_t hexDigit(char value)
{
    if (value >= '0' && value <= '9')
        return value - '0';
    if (value >= 'A' && value <= 'F')
        return value - 'A' + 10;
    if (value >= 'a' && value <= 'f')
        return value - 'a' + 10;
    return -1;
}

bool SensorHubUART::nmea_valid(const char *line)
{
    if (line == nullptr || *line != '$')
        return false;
    uint8_t checksum = 0;
    for (line++; *line && *line != '*'; line++)
        checksum ^= (uint8_t)*line;
    if (*line != '*')
        return false;
    int8_t high = hexDigit(line[1]);
    if (high < 0)
        return false;
    int8_t low = hexDigit(line[2]);
    return low >= 0 && checksum == (uint8_t)((high << 4) | low);
}
