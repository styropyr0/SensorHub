#ifndef SENSOR_HUB_ANALOG_H
#define SENSOR_HUB_ANALOG_H

#include "Arduino.h"

#ifdef __cplusplus

// Reference voltage and resolution of the board's ADC, used as defaults.
#if defined(ARDUINO_ARCH_ESP32)
#define SENSORHUB_ADC_VREF 3.3f
#define SENSORHUB_ADC_BITS 12
#elif defined(ARDUINO_ARCH_ESP8266)
#define SENSORHUB_ADC_VREF 1.0f
#define SENSORHUB_ADC_BITS 10
#elif defined(__AVR__)
#define SENSORHUB_ADC_VREF 5.0f
#define SENSORHUB_ADC_BITS 10
#else
#define SENSORHUB_ADC_VREF 3.3f
#define SENSORHUB_ADC_BITS 10
#endif

/**
 * @class SensorHubAnalog
 * @brief Analog sensors: averaging, oversampling, voltage and resistance.
 *
 * Sampling uses integer maths only. Floating point is used just for the final
 * conversion to volts or ohms, with the scale factor calculated once.
 */
class SensorHubAnalog
{
public:
    /**
     * @brief Constructs an analog sensor object.
     * @param pin The analog input pin.
     * @param vref The ADC reference voltage.
     * @param resolutionBits The ADC resolution in bits.
     */
    SensorHubAnalog(uint8_t pin, float vref = SENSORHUB_ADC_VREF, uint8_t resolutionBits = SENSORHUB_ADC_BITS);

    /** @brief Changes the reference voltage and the resolution. */
    void set_reference(float vref, uint8_t resolutionBits);

    /** @brief Reads one raw sample. */
    uint16_t read_raw() { return (uint16_t)analogRead(pin); }

    /**
     * @brief Reads several samples and returns their rounded average.
     * @param samples Number of samples, 1 to 255.
     */
    uint16_t read_average(uint8_t samples);

    /**
     * @brief Reads several samples and returns the middle one. Rejects spikes.
     * @param samples Number of samples, 1 to 15.
     */
    uint16_t read_median(uint8_t samples);

    /**
     * @brief Gains extra bits of resolution by oversampling.
     * Each extra bit takes four times as many samples (4, 16, 64, 256).
     * @param extraBits Extra bits wanted, 1 to 4.
     * @returns A value with (resolution + extraBits) bits.
     */
    uint16_t read_oversampled(uint8_t extraBits);

    /** @brief Converts a raw sample to volts. */
    float to_voltage(uint16_t raw) const { return raw * voltsPerCount; }

    /**
     * @brief Reads the input voltage.
     * @param samples Number of samples to average.
     */
    float read_voltage(uint8_t samples = 1) { return to_voltage(read_average(samples)); }

    /**
     * @brief Reads the resistance of a sensor wired as a voltage divider.
     * @param seriesOhms The fixed resistor of the divider.
     * @param sensorToGround True if the sensor is between the pin and ground,
     *                       false if it is between the pin and the supply.
     * @param samples Number of samples to average.
     * @returns The resistance in ohms, or a negative value if it cannot be calculated.
     */
    float read_resistance(float seriesOhms, bool sensorToGround = true, uint8_t samples = 8);

    /**
     * @brief Converts the resistance of an NTC thermistor to degrees Celsius
     * using the Beta equation.
     * @param resistance The measured resistance in ohms.
     * @param nominalOhms The resistance at the nominal temperature.
     * @param beta The Beta coefficient of the thermistor.
     * @param nominalCelsius The nominal temperature, usually 25.
     */
    static float thermistor_celsius(float resistance, float nominalOhms = 10000.0f, float beta = 3950.0f, float nominalCelsius = 25.0f);

private:
    uint8_t pin;
    uint16_t fullScale;
    float voltsPerCount;
};

#endif // __cplusplus
#endif // SENSOR_HUB_ANALOG_H
