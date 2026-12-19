#ifndef SENSOR_HUB_PWM_H
#define SENSOR_HUB_PWM_H

#include "Arduino.h"

#ifdef __cplusplus

/**
 * @class SensorHubPWM
 * @brief PWM output for sensor heaters, IR emitters, fans, excitation signals and LEDs.
 *
 * On ESP32 the LEDC peripheral is used, with a real frequency and resolution.
 * On ESP8266 the frequency and resolution apply to every PWM pin.
 * On other boards analogWrite() is used: 8-bit duty at the fixed frequency of the pin.
 *
 * To read a PWM signal, use SensorHubPulse::begin_pwm().
 */
class SensorHubPWM
{
public:
    /**
     * @brief Constructs a PWM output. The pin is not touched here.
     * @param pin A PWM capable pin.
     */
    explicit SensorHubPWM(uint8_t pin);

    /**
     * @brief Starts the PWM output at zero duty.
     * @param frequency The PWM frequency in Hz, where the board supports it.
     * @param resolutionBits Duty resolution in bits, 1 to 16.
     * @returns True on success.
     */
    bool begin(uint32_t frequency = 1000, uint8_t resolutionBits = 8);

    /**
     * @brief Changes the frequency.
     * @returns False on boards with a fixed PWM frequency.
     */
    bool set_frequency(uint32_t frequency);

    /** @returns The largest duty value, e.g. 255 at 8 bits. */
    uint32_t max_duty() const { return maxDuty; }

    /** @brief Sets the duty as a raw value from 0 to max_duty(). */
    void write_raw(uint32_t duty);

    /** @brief Sets the duty in tenths of a percent, 0 to 1000. Integer maths only. */
    void write_permille(uint16_t permille);

    /** @brief Sets the duty as a fraction from 0.0 to 1.0. */
    void write_duty(float fraction);

    /** @returns The duty last written, as a raw value. */
    uint32_t read_raw() const { return current; }

    /** @brief Stops the output and drives the pin low. */
    void stop();

private:
    uint32_t maxDuty = 255;
    uint32_t current = 0;
    uint32_t frequency = 1000;
    uint8_t pin;
    uint8_t bits = 8;
    int8_t channel = -1;
    bool started = false;
};

#endif // __cplusplus
#endif // SENSOR_HUB_PWM_H
