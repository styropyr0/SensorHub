#ifndef SENSOR_HUB_PROCESSING_H
#define SENSOR_HUB_PROCESSING_H

#include "Arduino.h"
#include <math.h>

#ifdef __cplusplus

/**
 * @file SensorHubProcessing.h
 * @brief Filters, calibration, thresholds, statistics and unit conversion.
 *
 * Everything here is header-only and templated, so only what a sketch uses is
 * compiled in. Buffer sizes are fixed at compile time and nothing is allocated
 * on the heap. Integer types are supported wherever it makes sense, so 8-bit
 * boards can avoid floating point.
 */

// Type used to add up samples of type T without overflowing.
template <typename T>
struct SHSumType
{
    typedef int32_t type;
};
template <>
struct SHSumType<float>
{
    typedef float type;
};
template <>
struct SHSumType<double>
{
    typedef double type;
};
template <>
struct SHSumType<int32_t>
{
    typedef int64_t type;
};
template <>
struct SHSumType<uint32_t>
{
    typedef uint64_t type;
};

// ---------------------------------------------------------------------------
// Filters
// ---------------------------------------------------------------------------

/**
 * @brief Moving average over the last N samples.
 * A running sum is kept, so adding a sample costs the same for any N.
 * @tparam T Sample type, e.g. int16_t or float.
 * @tparam N Window size, 1 to 255.
 */
template <typename T, uint8_t N>
class SHMovingAverage
{
public:
    typedef typename SHSumType<T>::type Sum;

    /** @brief Adds a sample and returns the new average. */
    T add(T sample)
    {
        if (filled < N)
            filled++;
        else
            sum -= buffer[index];
        buffer[index] = sample;
        sum += sample;
        if (++index >= N)
            index = 0;
        return value();
    }

    /** @returns The current average, 0 before the first sample. */
    T value() const
    {
        if (filled == N)
            return (T)(sum / (Sum)N); // Constant divisor, the compiler optimises it
        return filled ? (T)(sum / (Sum)filled) : (T)0;
    }

    /** @returns True once N samples have been added. */
    bool full() const { return filled == N; }

    /** @brief Forgets every sample. */
    void reset()
    {
        sum = 0;
        index = 0;
        filled = 0;
    }

private:
    T buffer[N];
    Sum sum = 0;
    uint8_t index = 0, filled = 0;
};

/**
 * @brief Median of the last N samples. Removes spikes without smearing edges.
 * @tparam T Sample type.
 * @tparam N Window size, an odd number from 3 to 31 works best.
 */
template <typename T, uint8_t N>
class SHMedian
{
public:
    /** @brief Adds a sample and returns the new median. */
    T add(T sample)
    {
        buffer[index] = sample;
        if (++index >= N)
            index = 0;
        if (filled < N)
            filled++;
        return value();
    }

    /** @returns The current median, 0 before the first sample. */
    T value() const
    {
        if (filled == 0)
            return (T)0;
        // Insertion sort of a copy, fastest for the small windows used here.
        T sorted[N];
        for (uint8_t i = 0; i < filled; i++)
        {
            T sample = buffer[i];
            uint8_t j = i;
            while (j > 0 && sorted[j - 1] > sample)
            {
                sorted[j] = sorted[j - 1];
                j--;
            }
            sorted[j] = sample;
        }
        return sorted[filled / 2];
    }

    /** @brief Forgets every sample. */
    void reset()
    {
        index = 0;
        filled = 0;
    }

private:
    T buffer[N];
    uint8_t index = 0, filled = 0;
};

/**
 * @brief Exponential low-pass filter: output += alpha * (input - output).
 * Uses 8 bytes of RAM however strong the smoothing is.
 */
class SHLowPass
{
public:
    /**
     * @param alpha 0 to 1. Small values smooth more and respond slower.
     */
    explicit SHLowPass(float alpha = 0.1f) : alpha(alpha) {}

    /** @brief Changes the smoothing factor. */
    void set_alpha(float alpha) { this->alpha = alpha; }

    /**
     * @brief Sets the smoothing from a time constant.
     * @param timeConstant Time to reach 63 % of a step, in any unit.
     * @param interval Time between samples, in the same unit.
     */
    void set_time_constant(float timeConstant, float interval) { alpha = interval / (timeConstant + interval); }

    /** @brief Adds a sample and returns the filtered value. */
    float add(float sample)
    {
        if (!primed)
        {
            output = sample;
            primed = true;
        }
        else
        {
            output += alpha * (sample - output);
        }
        return output;
    }

    /** @returns The filtered value. */
    float value() const { return output; }

    /** @brief Restarts the filter at the next sample. */
    void reset() { primed = false; }

private:
    float alpha;
    float output = 0;
    bool primed = false;
};

/**
 * @brief Exponential low-pass filter using only integer shifts and adds.
 * The smoothing factor is 1 / 2^SHIFT. No multiply, divide or float.
 * The input must fit in (31 - SHIFT) bits.
 * @tparam SHIFT 1 to 15, larger values smooth more.
 */
template <uint8_t SHIFT>
class SHLowPassInt
{
public:
    /** @brief Adds a sample and returns the filtered value. */
    int32_t add(int32_t sample)
    {
        if (!primed)
        {
            state = sample * ((int32_t)1 << SHIFT);
            primed = true;
        }
        else
        {
            state += sample - value();
        }
        return value();
    }

    /** @returns The filtered value. */
    int32_t value() const { return state >> SHIFT; }

    /** @brief Restarts the filter at the next sample. */
    void reset() { primed = false; }

private:
    int32_t state = 0;
    bool primed = false;
};

// ---------------------------------------------------------------------------
// Calibration and unit scaling
// ---------------------------------------------------------------------------

/**
 * @brief Linear calibration: output = input * scale + offset.
 * Converts raw counts to physical units, or corrects a sensor against a reference.
 */
class SHLinear
{
public:
    SHLinear(float scale = 1.0f, float offset = 0.0f) : scale(scale), offset(offset) {}

    /**
     * @brief Calculates scale and offset from two known points.
     * @param raw1 Sensor reading at the first point.
     * @param reference1 True value at the first point.
     * @param raw2 Sensor reading at the second point.
     * @param reference2 True value at the second point.
     * @returns False if both readings are equal.
     */
    bool set_two_point(float raw1, float reference1, float raw2, float reference2)
    {
        if (raw1 == raw2)
            return false;
        scale = (reference2 - reference1) / (raw2 - raw1);
        offset = reference1 - raw1 * scale;
        return true;
    }

    /** @brief Applies the calibration. */
    float apply(float input) const { return input * scale + offset; }

    float scale, offset;
};

/**
 * @brief Maps a value from one range to another.
 * @param clamp Limits the result to the output range.
 */
inline float sh_map(float value, float inMin, float inMax, float outMin, float outMax, bool clamp = true)
{
    if (inMax == inMin)
        return outMin;
    float result = (value - inMin) * (outMax - outMin) / (inMax - inMin) + outMin;
    if (clamp)
    {
        float low = outMin < outMax ? outMin : outMax;
        float high = outMin < outMax ? outMax : outMin;
        if (result < low)
            result = low;
        if (result > high)
            result = high;
    }
    return result;
}

/**
 * @brief Lookup table with linear interpolation, for non-linear sensors.
 * @param inputs Table inputs in ascending order.
 * @param outputs Table outputs, one per input.
 * @param count Number of table entries, at least 2.
 * @param value The input to convert. Values outside the table return the end entries.
 */
inline float sh_interpolate(const float *inputs, const float *outputs, uint8_t count, float value)
{
    if (count == 0)
        return 0.0f;
    if (value <= inputs[0])
        return outputs[0];
    if (value >= inputs[count - 1])
        return outputs[count - 1];

    uint8_t i = 1;
    while (inputs[i] < value)
        i++;
    float span = inputs[i] - inputs[i - 1];
    if (span == 0.0f)
        return outputs[i];
    return outputs[i - 1] + (outputs[i] - outputs[i - 1]) * (value - inputs[i - 1]) / span;
}

/**
 * @brief Integer lookup table with linear interpolation. No floating point.
 */
inline int16_t sh_interpolate_int(const int16_t *inputs, const int16_t *outputs, uint8_t count, int16_t value)
{
    if (count == 0)
        return 0;
    if (value <= inputs[0])
        return outputs[0];
    if (value >= inputs[count - 1])
        return outputs[count - 1];

    uint8_t i = 1;
    while (inputs[i] < value)
        i++;
    int32_t span = (int32_t)inputs[i] - inputs[i - 1];
    if (span == 0)
        return outputs[i];
    return (int16_t)(outputs[i - 1] + ((int32_t)outputs[i] - outputs[i - 1]) * ((int32_t)value - inputs[i - 1]) / span);
}

// ---------------------------------------------------------------------------
// Thresholds
// ---------------------------------------------------------------------------

/**
 * @brief Two-level threshold. The state turns on at or above the high level
 * and off at or below the low level, so noise near one level cannot toggle it.
 * @tparam T Value type.
 */
template <typename T = float>
class SHHysteresis
{
public:
    SHHysteresis(T low, T high, bool initial = false) : low(low), high(high), state(initial) {}

    /** @brief Feeds a value and returns the state. */
    bool update(T value)
    {
        bool previous = state;
        if (value >= high)
            state = true;
        else if (value <= low)
            state = false;
        flipped = state != previous;
        return state;
    }

    /** @returns The current state. */
    bool is_on() const { return state; }

    /** @returns True if the last update() changed the state. */
    bool changed() const { return flipped; }

    T low, high;

private:
    bool state;
    bool flipped = false;
};

/**
 * @brief Reports a value only when it has moved by a set amount.
 * Useful to send or log data only when something happened.
 * @tparam T Value type.
 */
template <typename T = float>
class SHChange
{
public:
    explicit SHChange(T delta) : delta(delta) {}

    /**
     * @brief Feeds a value.
     * @returns True if it differs from the last reported value by delta or more.
     */
    bool update(T value)
    {
        T difference = value > reported ? value - reported : reported - value;
        if (primed && difference < delta)
            return false;
        reported = value;
        primed = true;
        return true;
    }

    /** @returns The last reported value. */
    T value() const { return reported; }

    T delta;

private:
    T reported = 0;
    bool primed = false;
};

// ---------------------------------------------------------------------------
// Statistics
// ---------------------------------------------------------------------------

/**
 * @brief Running minimum, maximum, mean and standard deviation.
 * Samples are not stored, the memory use is constant.
 */
class SHStats
{
public:
    /** @brief Adds a sample. */
    void add(float sample)
    {
        if (samples == 0)
        {
            lowest = highest = sample;
        }
        else
        {
            if (sample < lowest)
                lowest = sample;
            if (sample > highest)
                highest = sample;
        }
        samples++;
        // Welford's method, stable without keeping the samples
        float delta = sample - average;
        average += delta / samples;
        spread += delta * (sample - average);
    }

    uint32_t count() const { return samples; }
    float minimum() const { return lowest; }
    float maximum() const { return highest; }
    float mean() const { return average; }

    /** @returns The sample variance. */
    float variance() const { return samples > 1 ? spread / (samples - 1) : 0.0f; }

    /** @returns The sample standard deviation. */
    float stddev() const { return sqrtf(variance()); }

    /** @brief Forgets every sample. */
    void reset()
    {
        samples = 0;
        average = spread = lowest = highest = 0;
    }

private:
    uint32_t samples = 0;
    float average = 0, spread = 0, lowest = 0, highest = 0;
};

// ---------------------------------------------------------------------------
// Unit conversion
// ---------------------------------------------------------------------------

namespace SHUnits
{
inline float celsius_to_fahrenheit(float celsius) { return celsius * 1.8f + 32.0f; }
inline float fahrenheit_to_celsius(float fahrenheit) { return (fahrenheit - 32.0f) / 1.8f; }
inline float celsius_to_kelvin(float celsius) { return celsius + 273.15f; }

inline float pa_to_hpa(float pascal) { return pascal * 0.01f; }
inline float hpa_to_inhg(float hpa) { return hpa * 0.0295300f; }
inline float hpa_to_mmhg(float hpa) { return hpa * 0.750062f; }

/** @brief Altitude in metres from pressure, using the barometric formula. */
inline float altitude_m(float hpa, float seaLevelHpa = 1013.25f)
{
    return 44330.0f * (1.0f - powf(hpa / seaLevelHpa, 0.1903f));
}

/** @brief Sea level pressure from the pressure measured at a known altitude. */
inline float sea_level_hpa(float hpa, float altitudeM)
{
    return hpa / powf(1.0f - altitudeM / 44330.0f, 5.255f);
}

/** @brief Dew point in degrees Celsius from temperature and relative humidity. */
inline float dew_point_c(float celsius, float humidityPercent)
{
    float gamma = logf(humidityPercent * 0.01f) + 17.62f * celsius / (243.12f + celsius);
    return 243.12f * gamma / (17.62f - gamma);
}

inline float ms_to_kmh(float ms) { return ms * 3.6f; }
inline float ms_to_mph(float ms) { return ms * 2.236936f; }
inline float ms_to_knots(float ms) { return ms * 1.943844f; }

inline float g_to_ms2(float g) { return g * 9.80665f; }
inline float dps_to_rads(float dps) { return dps * 0.01745329f; }
}

#endif // __cplusplus
#endif // SENSOR_HUB_PROCESSING_H
