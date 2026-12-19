// Pulse counting, frequency, PWM input and PWM output.
//  - A flow meter or anemometer on PULSE_PIN gives one pulse per unit.
//  - A PWM output sensor on PWM_IN_PIN encodes its value in the duty cycle.
//  - PWM_OUT_PIN drives a load, here at 25 %.

#include <SensorHubPulse.h>
#include <SensorHubPWM.h>

#if defined(ARDUINO_ARCH_ESP32) || defined(ARDUINO_ARCH_ESP8266)
const uint8_t PULSE_PIN = 4, PWM_IN_PIN = 5, PWM_OUT_PIN = 12;
#else
const uint8_t PULSE_PIN = 2, PWM_IN_PIN = 3, PWM_OUT_PIN = 9; // Uno interrupt pins
#endif

SensorHubPulse flow(PULSE_PIN);
SensorHubPulse pwmSensor(PWM_IN_PIN);
SensorHubPWM output(PWM_OUT_PIN);

void setup() {
    Serial.begin(115200);

    flow.begin(RISING, INPUT_PULLUP);
    flow.set_debounce(2000);        // Ignore contact bounce shorter than 2 ms

    pwmSensor.begin_pwm();

    output.begin(1000, 8);          // 1 kHz where the board supports it, 8-bit
    output.write_permille(250);     // 25.0 %
}

void loop() {
    Serial.print("Pulses: ");
    Serial.print(flow.count());
    Serial.print("  frequency: ");
    Serial.print(flow.frequency());
    Serial.print(" Hz  average rate: ");
    Serial.print(flow.rate());
    Serial.println(" Hz");

    // MH-Z19 style: the high time carries the value.
    Serial.print("PWM duty: ");
    Serial.print(pwmSensor.duty() * 100.0f);
    Serial.print(" %  high: ");
    Serial.print(pwmSensor.high_us());
    Serial.print(" us  period: ");
    Serial.print(pwmSensor.period_us());
    Serial.println(" us");

    delay(1000);
}
