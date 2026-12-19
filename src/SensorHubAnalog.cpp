#include "SensorHubAnalog.h"
#include <math.h>

SensorHubAnalog::SensorHubAnalog(uint8_t pin, float vref, uint8_t resolutionBits) : pin(pin)
{
    set_reference(vref, resolutionBits);
}

void SensorHubAnalog::set_reference(float vref, uint8_t resolutionBits)
{
    if (resolutionBits == 0 || resolutionBits > 16)
        resolutionBits = SENSORHUB_ADC_BITS;
    fullScale = (uint16_t)((1UL << resolutionBits) - 1);
    voltsPerCount = vref / fullScale;
}

uint16_t SensorHubAnalog::read_average(uint8_t samples)
{
    if (samples <= 1)
        return read_raw();
    uint32_t sum = 0;
    for (uint8_t i = 0; i < samples; i++)
        sum += (uint16_t)analogRead(pin);
    return (uint16_t)((sum + samples / 2) / samples);
}

uint16_t SensorHubAnalog::read_median(uint8_t samples)
{
    uint16_t values[15];
    if (samples == 0)
        samples = 1;
    if (samples > 15)
        samples = 15;

    // Insertion sort while sampling, the buffer is always small.
    for (uint8_t i = 0; i < samples; i++)
    {
        uint16_t value = (uint16_t)analogRead(pin);
        uint8_t j = i;
        while (j > 0 && values[j - 1] > value)
        {
            values[j] = values[j - 1];
            j--;
        }
        values[j] = value;
    }
    return values[samples / 2];
}

uint16_t SensorHubAnalog::read_oversampled(uint8_t extraBits)
{
    if (extraBits == 0)
        return read_raw();
    if (extraBits > 4)
        extraBits = 4;

    uint16_t samples = (uint16_t)1 << (2 * extraBits);
    uint32_t sum = 0;
    for (uint16_t i = 0; i < samples; i++)
        sum += (uint16_t)analogRead(pin);
    uint32_t value = sum >> extraBits;
    return value > 0xFFFF ? (uint16_t)0xFFFF : (uint16_t)value;
}

float SensorHubAnalog::read_resistance(float seriesOhms, bool sensorToGround, uint8_t samples)
{
    uint16_t raw = read_average(samples);
    if (raw == 0 || raw >= fullScale)
        return -1.0f; // Open or shorted, the divider equation has no answer
    float ratio = (float)raw / fullScale;
    return sensorToGround ? seriesOhms * ratio / (1.0f - ratio)
                          : seriesOhms * (1.0f - ratio) / ratio;
}

float SensorHubAnalog::thermistor_celsius(float resistance, float nominalOhms, float beta, float nominalCelsius)
{
    if (resistance <= 0.0f)
        return NAN;
    float inverse = 1.0f / (nominalCelsius + 273.15f) + logf(resistance / nominalOhms) / beta;
    return 1.0f / inverse - 273.15f;
}
