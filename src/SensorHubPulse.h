#ifndef SENSOR_HUB_PULSE_H
#define SENSOR_HUB_PULSE_H

#include "Arduino.h"
#include "SensorHubBus.h"

#ifdef __cplusplus

/**
 * @brief How many SensorHubPulse objects can be active at once on boards that
 * cannot pass an argument to an interrupt handler (AVR, SAM and others).
 * ESP32 and ESP8266 have no limit. Define it before including this file to change it.
 */
#ifndef SENSORHUB_MAX_INTERRUPTS
#define SENSORHUB_MAX_INTERRUPTS 4
#endif

/**
 * @class SensorHubPulse
 * @brief Interrupt driven pulse counting, frequency, PWM capture and data-ready pins.
 *
 * One class covers four jobs:
 *  - Counting pulses from flow meters, anemometers, rain gauges and tachometers.
 *  - Measuring frequency, from the time between edges or from a count over time.
 *  - Decoding PWM output sensors: high time, period and duty cycle.
 *  - Watching a data-ready or interrupt pin so the sensor is read only when it signals.
 *
 * The interrupt handler only stores a few integers, all maths runs in the
 * calling code. The pin must support external interrupts.
 */
class SensorHubPulse
{
public:
    /**
     * @brief Constructs a pulse input. The pin is not touched here.
     * @param pin An interrupt capable pin.
     */
    explicit SensorHubPulse(uint8_t pin);

    ~SensorHubPulse();

    /**
     * @brief Starts counting edges.
     * @param edge RISING, FALLING or CHANGE.
     * @param inputMode INPUT or INPUT_PULLUP.
     * @returns False if the pin has no interrupt or no interrupt slot is free.
     */
    bool begin(int edge = RISING, int inputMode = INPUT);

    /**
     * @brief Starts capturing a PWM signal: high time and period of every cycle.
     * @param inputMode INPUT or INPUT_PULLUP.
     * @returns False if the pin has no interrupt or no interrupt slot is free.
     */
    bool begin_pwm(int inputMode = INPUT);

    /** @brief Detaches the interrupt. */
    void end();

    /**
     * @brief Ignores edges that follow the previous one too closely.
     * Use it for reed switches and other bouncing contacts.
     * @param microseconds Minimum time between two accepted edges, 0 turns it off.
     */
    void set_debounce(uint32_t microseconds);

    /**
     * @brief Sets after how long without an edge the signal counts as stopped.
     * frequency() then returns 0. One second by default.
     */
    void set_timeout(uint32_t microseconds) { timeoutUs = microseconds; }

    /** @returns The number of pulses counted so far. */
    uint32_t count();

    /** @returns The number of pulses counted, and sets the counter back to zero. */
    uint32_t take();

    /** @brief Clears the counter and the measurements. */
    void reset();

    /**
     * @brief Data-ready check: true once after one or more new pulses.
     * @returns True if a pulse arrived since the previous call.
     */
    bool triggered();

    /** @returns The time between the last two pulses in microseconds. */
    uint32_t period_us();

    /** @returns The length of the last high pulse in microseconds (PWM mode). */
    uint32_t high_us();

    /**
     * @brief Frequency from the time between the last two pulses.
     * Responds within one cycle, best for slow signals.
     * @returns The frequency in Hz, 0 if the signal has stopped.
     */
    float frequency();

    /**
     * @brief Frequency from the number of pulses since the previous call.
     * Averages over the whole interval, best for fast or uneven signals.
     * @returns The frequency in Hz.
     */
    float rate();

    /**
     * @brief Duty cycle of a PWM signal (PWM mode).
     * @returns 0.0 to 1.0. A signal that stays low gives 0, one that stays high gives 1.
     */
    float duty();

    /**
     * @brief Measures one PWM cycle without interrupts. Blocks while it waits.
     * Works on any digital pin.
     * @param pin The input pin.
     * @param highUs Receives the high time in microseconds.
     * @param periodUs Receives the period in microseconds.
     * @param timeoutUs How long to wait for each edge.
     * @returns False if no complete cycle was seen.
     */
    static bool measure_pwm(uint8_t pin, uint32_t *highUs, uint32_t *periodUs, uint32_t timeoutUs = 1000000UL);

    /** @returns The result of the most recent begin() as a SensorHubError. */
    uint8_t last_error() const { return lastError; }

    /** @brief Internal, called from the interrupt handler. */
    static void handle(SensorHubPulse *self);

private:
    bool attach(int edge, int inputMode, bool pwm);

    volatile uint32_t pulses = 0;
    volatile uint32_t lastEdge = 0;
    volatile uint32_t period = 0;
    volatile uint32_t highTime = 0;
    uint32_t debounceUs = 0;
    uint32_t timeoutUs = 1000000UL;
    uint32_t seenPulses = 0;
    uint32_t rateTime = 0;
    uint32_t rateCount = 0;
    uint8_t pin;
    int8_t slot = -1;
    bool capture = false;
    bool attached = false;
    uint8_t lastError = SH_OK;
};

/** @brief Alias for readability when the pin is a data-ready or interrupt line. */
typedef SensorHubPulse SensorHubInterrupt;

#endif // __cplusplus
#endif // SENSOR_HUB_PULSE_H
