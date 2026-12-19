#include "SensorHubPWM.h"

// arduino-esp32 3.x addresses LEDC by pin, 2.x by channel.
#if defined(ARDUINO_ARCH_ESP32)
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
#define SH_LEDC_BY_PIN 1
#else
#define SH_LEDC_BY_PIN 0
static uint8_t nextChannel = 0;
#endif
#endif

SensorHubPWM::SensorHubPWM(uint8_t pin) : pin(pin)
{
}

bool SensorHubPWM::begin(uint32_t frequency, uint8_t resolutionBits)
{
    if (resolutionBits == 0 || resolutionBits > 16)
        resolutionBits = 8;
    bits = resolutionBits;
    maxDuty = (1UL << bits) - 1;
    this->frequency = frequency;
    current = 0;

#if defined(ARDUINO_ARCH_ESP32)
#if SH_LEDC_BY_PIN
    if (!ledcAttach(pin, frequency, bits))
        return false;
    ledcWrite(pin, 0);
#else
    if (channel < 0)
    {
        if (nextChannel >= 16)
            return false;
        channel = (int8_t)nextChannel++;
    }
    if (ledcSetup((uint8_t)channel, frequency, bits) == 0)
        return false;
    ledcAttachPin(pin, (uint8_t)channel);
    ledcWrite((uint8_t)channel, 0);
#endif
#elif defined(ARDUINO_ARCH_ESP8266)
    pinMode(pin, OUTPUT);
    analogWriteFreq(frequency);
    analogWriteResolution(bits);
    analogWrite(pin, 0);
#else
    pinMode(pin, OUTPUT);
    analogWrite(pin, 0);
#endif

    started = true;
    return true;
}

bool SensorHubPWM::set_frequency(uint32_t frequency)
{
    this->frequency = frequency;
#if defined(ARDUINO_ARCH_ESP32)
    if (!started)
        return begin(frequency, bits);
#if SH_LEDC_BY_PIN
    bool ok = ledcChangeFrequency(pin, frequency, bits) != 0;
#else
    bool ok = ledcSetup((uint8_t)channel, frequency, bits) != 0;
#endif
    write_raw(current);
    return ok;
#elif defined(ARDUINO_ARCH_ESP8266)
    analogWriteFreq(frequency);
    return true;
#else
    return false;
#endif
}

void SensorHubPWM::write_raw(uint32_t duty)
{
    if (!started && !begin(frequency, bits))
        return;
    if (duty > maxDuty)
        duty = maxDuty;
    current = duty;

#if defined(ARDUINO_ARCH_ESP32)
#if SH_LEDC_BY_PIN
    ledcWrite(pin, duty);
#else
    ledcWrite((uint8_t)channel, duty);
#endif
#elif defined(ARDUINO_ARCH_ESP8266)
    analogWrite(pin, (int)duty);
#else
    // analogWrite() takes 8 bits here, scale the duty to match.
    analogWrite(pin, bits >= 8 ? (int)(duty >> (bits - 8)) : (int)(duty << (8 - bits)));
#endif
}

void SensorHubPWM::write_permille(uint16_t permille)
{
    if (permille > 1000)
        permille = 1000;
    write_raw((maxDuty * permille + 500) / 1000);
}

void SensorHubPWM::write_duty(float fraction)
{
    if (fraction < 0.0f)
        fraction = 0.0f;
    if (fraction > 1.0f)
        fraction = 1.0f;
    write_raw((uint32_t)(fraction * maxDuty + 0.5f));
}

void SensorHubPWM::stop()
{
    if (!started)
        return;
#if defined(ARDUINO_ARCH_ESP32)
#if SH_LEDC_BY_PIN
    ledcDetach(pin);
#else
    ledcDetachPin(pin);
#endif
    pinMode(pin, OUTPUT);
#endif
    digitalWrite(pin, LOW);
    current = 0;
    started = false;
}
