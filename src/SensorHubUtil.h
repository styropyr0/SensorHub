#ifndef SENSOR_HUB_UTIL_H
#define SENSOR_HUB_UTIL_H

#include "Arduino.h"

#ifdef __cplusplus

/**
 * @class SHTimer
 * @brief Non-blocking wait, a replacement for delay() around slow conversions.
 *
 * Start a conversion, call start() with its duration and keep running loop().
 * ready() becomes true once when the time has passed.
 */
class SHTimer
{
public:
    /** @brief Starts a wait of the given length. */
    void start(uint32_t milliseconds)
    {
        begun = millis();
        duration = milliseconds;
        active = true;
    }

    /** @brief Cancels the wait. */
    void stop() { active = false; }

    /** @returns True while the wait is in progress. */
    bool running() const { return active && millis() - begun < duration; }

    /** @returns True once, when a started wait has finished. */
    bool ready()
    {
        if (!active || millis() - begun < duration)
            return false;
        active = false;
        return true;
    }

    /**
     * @brief Periodic timer, independent of start().
     * @returns True once every interval.
     */
    bool every(uint32_t milliseconds)
    {
        uint32_t now = millis();
        if (now - lastTick < milliseconds)
            return false;
        lastTick = now;
        return true;
    }

private:
    uint32_t begun = 0, duration = 0, lastTick = 0;
    bool active = false;
};

/**
 * @class SensorHubPower
 * @brief Switches a sensor's supply through a pin or a transistor, with a
 * warm-up time. Saves power on battery projects.
 */
class SensorHubPower
{
public:
    /**
     * @param pin The pin that switches the sensor supply.
     * @param warmupMs Time the sensor needs after power-up before it can be read.
     * @param activeHigh True if a high level turns the sensor on.
     */
    SensorHubPower(uint8_t pin, uint16_t warmupMs = 0, bool activeHigh = true)
        : pin(pin), warmup(warmupMs), activeHigh(activeHigh)
    {
    }

    /** @brief Configures the pin with the sensor switched off. */
    void begin()
    {
        digitalWrite(pin, activeHigh ? LOW : HIGH);
        pinMode(pin, OUTPUT);
        powered = false;
    }

    /** @brief Switches the sensor on and returns immediately. Check ready() before reading. */
    void on()
    {
        if (powered)
            return;
        digitalWrite(pin, activeHigh ? HIGH : LOW);
        since = millis();
        powered = true;
    }

    /** @brief Switches the sensor on and waits for the warm-up time. */
    void on_and_wait()
    {
        on();
        uint32_t elapsed = millis() - since;
        if (elapsed < warmup)
            delay(warmup - elapsed);
    }

    /** @brief Switches the sensor off. */
    void off()
    {
        digitalWrite(pin, activeHigh ? LOW : HIGH);
        powered = false;
    }

    /** @returns True if the sensor is switched on. */
    bool is_on() const { return powered; }

    /** @returns True if the sensor is on and its warm-up time has passed. */
    bool ready() const { return powered && millis() - since >= warmup; }

private:
    uint32_t since = 0;
    uint8_t pin;
    uint16_t warmup;
    bool activeHigh;
    bool powered = false;
};

#endif // __cplusplus
#endif // SENSOR_HUB_UTIL_H
