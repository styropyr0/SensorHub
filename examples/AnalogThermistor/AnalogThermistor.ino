// Reads a 10k NTC thermistor and switches a fan with hysteresis.
// Wiring: VCC - 10k resistor - analog pin - thermistor - GND.

#include <SensorHubAnalog.h>
#include <SensorHubProcessing.h>

SensorHubAnalog thermistor(A0);       // Uses the board's reference and resolution
SHLowPass smooth(0.2f);               // Light smoothing
SHHysteresis<float> fan(28.0f, 30.0f); // On at 30 C, off again at 28 C

void setup() {
    Serial.begin(115200);
}

void loop() {
    float ohms = thermistor.read_resistance(10000.0f, true, 16);
    if (ohms < 0) {
        Serial.println("Thermistor open or shorted");
    } else {
        float celsius = smooth.add(SensorHubAnalog::thermistor_celsius(ohms, 10000.0f, 3950.0f));
        fan.update(celsius);

        Serial.print(celsius);
        Serial.print(" C  fan ");
        Serial.println(fan.is_on() ? "on" : "off");
    }
    delay(500);
}
