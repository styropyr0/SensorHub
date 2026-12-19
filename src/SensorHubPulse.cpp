#include "SensorHubPulse.h"

// Interrupt handlers must sit in RAM on the ESP chips.
#if defined(ARDUINO_ARCH_ESP32) || defined(ARDUINO_ARCH_ESP8266)
#define SH_ISR_ATTR IRAM_ATTR
#define SH_ISR_HAS_ARG 1
#else
#define SH_ISR_ATTR
#define SH_ISR_HAS_ARG 0
#endif

// Cores built on ArduinoCore-API use enums for pin modes and edges.
#if defined(ARDUINO_API_VERSION)
#define SH_EDGE(value) ((PinStatus)(value))
#define SH_PIN_MODE(value) ((PinMode)(value))
#else
#define SH_EDGE(value) (value)
#define SH_PIN_MODE(value) (value)
#endif

void SH_ISR_ATTR SensorHubPulse::handle(SensorHubPulse *self)
{
    uint32_t now = micros();
    uint32_t elapsed = now - self->lastEdge;

    if (self->capture)
    {
        if (digitalRead(self->pin))
        {
            // Rising edge, one full cycle has passed
            self->period = elapsed;
            self->lastEdge = now;
            self->pulses = self->pulses + 1;
        }
        else
        {
            self->highTime = elapsed;
        }
        return;
    }

    if (elapsed < self->debounceUs && self->pulses != 0)
        return;
    self->period = elapsed;
    self->lastEdge = now;
    self->pulses = self->pulses + 1;
}

#if SH_ISR_HAS_ARG

static void SH_ISR_ATTR pulseIsr(void *self)
{
    SensorHubPulse::handle((SensorHubPulse *)self);
}

#else

// Plain interrupt handlers take no argument, so each slot gets its own.
static SensorHubPulse *slots[SENSORHUB_MAX_INTERRUPTS];

#define SH_SLOT_ISR(n) \
    static void slotIsr##n() { SensorHubPulse::handle(slots[n]); }

SH_SLOT_ISR(0)
#if SENSORHUB_MAX_INTERRUPTS > 1
SH_SLOT_ISR(1)
#endif
#if SENSORHUB_MAX_INTERRUPTS > 2
SH_SLOT_ISR(2)
#endif
#if SENSORHUB_MAX_INTERRUPTS > 3
SH_SLOT_ISR(3)
#endif
#if SENSORHUB_MAX_INTERRUPTS > 4
SH_SLOT_ISR(4)
#endif
#if SENSORHUB_MAX_INTERRUPTS > 5
SH_SLOT_ISR(5)
#endif
#if SENSORHUB_MAX_INTERRUPTS > 6
SH_SLOT_ISR(6)
#endif
#if SENSORHUB_MAX_INTERRUPTS > 7
SH_SLOT_ISR(7)
#endif

static void (*const slotHandlers[])() = {
    slotIsr0,
#if SENSORHUB_MAX_INTERRUPTS > 1
    slotIsr1,
#endif
#if SENSORHUB_MAX_INTERRUPTS > 2
    slotIsr2,
#endif
#if SENSORHUB_MAX_INTERRUPTS > 3
    slotIsr3,
#endif
#if SENSORHUB_MAX_INTERRUPTS > 4
    slotIsr4,
#endif
#if SENSORHUB_MAX_INTERRUPTS > 5
    slotIsr5,
#endif
#if SENSORHUB_MAX_INTERRUPTS > 6
    slotIsr6,
#endif
#if SENSORHUB_MAX_INTERRUPTS > 7
    slotIsr7,
#endif
};

#endif // SH_ISR_HAS_ARG

SensorHubPulse::SensorHubPulse(uint8_t pin) : pin(pin)
{
}

SensorHubPulse::~SensorHubPulse()
{
    end();
}

bool SensorHubPulse::begin(int edge, int inputMode)
{
    return attach(edge, inputMode, false);
}

bool SensorHubPulse::begin_pwm(int inputMode)
{
    return attach(CHANGE, inputMode, true);
}

bool SensorHubPulse::attach(int edge, int inputMode, bool pwm)
{
    end();

    int interrupt = digitalPinToInterrupt(pin);
    if (interrupt < 0)
    {
        lastError = SH_ERR_INVALID_ARG;
        return false;
    }

    pinMode(pin, SH_PIN_MODE(inputMode));
    capture = pwm;
    reset();

#if SH_ISR_HAS_ARG
    attachInterruptArg(interrupt, pulseIsr, this, edge);
#else
    for (uint8_t i = 0; i < (uint8_t)(sizeof(slotHandlers) / sizeof(slotHandlers[0])); i++)
    {
        if (slots[i] == nullptr)
        {
            slot = (int8_t)i;
            break;
        }
    }
    if (slot < 0)
    {
        lastError = SH_ERR_OTHER; // Every slot is taken, raise SENSORHUB_MAX_INTERRUPTS
        return false;
    }
    slots[slot] = this;
    attachInterrupt(interrupt, slotHandlers[slot], SH_EDGE(edge));
#endif

    attached = true;
    lastError = SH_OK;
    return true;
}

void SensorHubPulse::end()
{
    if (!attached)
        return;
    detachInterrupt(digitalPinToInterrupt(pin));
#if !SH_ISR_HAS_ARG
    if (slot >= 0)
        slots[slot] = nullptr;
    slot = -1;
#endif
    attached = false;
}

void SensorHubPulse::set_debounce(uint32_t microseconds)
{
    noInterrupts();
    debounceUs = microseconds;
    interrupts();
}

uint32_t SensorHubPulse::count()
{
    noInterrupts();
    uint32_t value = pulses;
    interrupts();
    return value;
}

uint32_t SensorHubPulse::take()
{
    noInterrupts();
    uint32_t value = pulses;
    pulses = 0;
    interrupts();
    seenPulses = 0;
    rateCount = 0;
    return value;
}

void SensorHubPulse::reset()
{
    noInterrupts();
    pulses = 0;
    period = 0;
    highTime = 0;
    lastEdge = micros();
    interrupts();
    seenPulses = 0;
    rateCount = 0;
    rateTime = micros();
}

bool SensorHubPulse::triggered()
{
    uint32_t value = count();
    if (value == seenPulses)
        return false;
    seenPulses = value;
    return true;
}

uint32_t SensorHubPulse::period_us()
{
    noInterrupts();
    uint32_t value = pulses >= 2 ? period : 0;
    interrupts();
    return value;
}

uint32_t SensorHubPulse::high_us()
{
    noInterrupts();
    uint32_t value = highTime;
    interrupts();
    return value;
}

float SensorHubPulse::frequency()
{
    noInterrupts();
    uint32_t cycle = period, last = lastEdge, total = pulses;
    interrupts();

    // The first pulse has no previous one to measure from.
    if (total < 2 || cycle == 0 || micros() - last > timeoutUs)
        return 0.0f;
    return 1000000.0f / cycle;
}

float SensorHubPulse::rate()
{
    uint32_t now = micros();
    uint32_t elapsed = now - rateTime;
    if (elapsed == 0)
        return 0.0f;
    uint32_t total = count();
    uint32_t added = total - rateCount;
    rateTime = now;
    rateCount = total;
    return added * 1000000.0f / elapsed;
}

float SensorHubPulse::duty()
{
    noInterrupts();
    uint32_t cycle = period, high = highTime, last = lastEdge, total = pulses;
    interrupts();

    // No edges means the line is held at one level: 0 % or 100 %.
    if (micros() - last > timeoutUs)
        return digitalRead(pin) ? 1.0f : 0.0f;
    if (total < 2 || cycle == 0)
        return 0.0f;
    return high >= cycle ? 1.0f : (float)high / cycle;
}

bool SensorHubPulse::measure_pwm(uint8_t pin, uint32_t *highUs, uint32_t *periodUs, uint32_t timeoutUs)
{
    uint32_t high = pulseIn(pin, HIGH, timeoutUs);
    if (high == 0)
        return false;
    uint32_t low = pulseIn(pin, LOW, timeoutUs);
    if (low == 0)
        return false;
    if (highUs != nullptr)
        *highUs = high;
    if (periodUs != nullptr)
        *periodUs = high + low;
    return true;
}
