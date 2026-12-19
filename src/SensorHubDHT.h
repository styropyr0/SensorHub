#ifndef SENSOR_HUB_DHT_H
#define SENSOR_HUB_DHT_H

#include "Arduino.h"
#include "SensorHubBus.h"

#ifdef __cplusplus

#define SH_DHT11 11
#define SH_DHT22 22 ///< Also DHT21, AM2301, AM2302 and AM2320 in single-wire mode.

/**
 * @class SensorHubDHT
 * @brief DHT11 and DHT22 temperature and humidity sensors.
 *
 * Readings are kept as integers in tenths of a unit, floating point is only
 * used if the float getters are called. The sensors cannot be read more often
 * than once per second (DHT11) or every two seconds (DHT22), so read() returns
 * the previous result when it is called sooner.
 */
class SensorHubDHT
{
public:
    /**
     * @brief Constructs a DHT sensor object.
     * @param pin The data pin, with a pull-up resistor to VCC.
     * @param type SH_DHT11 or SH_DHT22.
     */
    SensorHubDHT(uint8_t pin, uint8_t type = SH_DHT22);

    /** @brief Configures the pin. Call once in setup(). */
    void begin();

    /**
     * @brief Reads the sensor. Takes about 5 ms (DHT22) or 25 ms (DHT11).
     * @param force Read even if the minimum interval has not passed.
     * @returns True if the values are valid.
     */
    bool read(bool force = false);

    /** @returns Temperature in tenths of a degree Celsius, e.g. 234 for 23.4. */
    int16_t temperature_x10() const { return temperatureX10; }

    /** @returns Relative humidity in tenths of a percent, e.g. 456 for 45.6. */
    int16_t humidity_x10() const { return humidityX10; }

    /** @returns Temperature in degrees Celsius. */
    float temperature() const { return temperatureX10 * 0.1f; }

    /** @returns Relative humidity in percent. */
    float humidity() const { return humidityX10 * 0.1f; }

    /** @returns The result of the most recent read as a SensorHubError. */
    uint8_t last_error() const { return lastError; }

private:
    uint32_t expectPulse(bool level);

    uint32_t lastRead = 0;
    uint32_t maxCycles;
    int16_t temperatureX10 = 0, humidityX10 = 0;
    uint8_t pin, type;
    uint8_t lastError = SH_ERR_TIMEOUT;
    bool hasRead = false;
};

#endif // __cplusplus
#endif // SENSOR_HUB_DHT_H
