// Filters, calibration, change detection and statistics on an analog input.
// None of these classes allocate memory, and the integer ones avoid floats.

#include <SensorHubAnalog.h>
#include <SensorHubProcessing.h>

SensorHubAnalog input(A0);

SHMovingAverage<uint16_t, 8> average; // Mean of the last 8 samples
SHMedian<uint16_t, 5> median;         // Middle of the last 5, removes spikes
SHLowPassInt<3> lowPass;              // Integer low-pass, factor 1/8
SHLinear calibration;                 // Raw counts to physical units
SHChange<float> report(0.5f);         // Only report moves of 0.5 or more
SHStats stats;

// A non-linear sensor described by a table: sensor volts to distance in cm.
const float TABLE_VOLTS[] = {0.4f, 0.6f, 1.0f, 1.6f, 2.4f};
const float TABLE_CM[] = {80.0f, 50.0f, 30.0f, 18.0f, 10.0f};

void setup() {
    Serial.begin(115200);

    // Two-point calibration: 100 counts read 0.0 units, 900 counts read 50.0 units.
    calibration.set_two_point(100, 0.0f, 900, 50.0f);
}

void loop() {
    uint16_t raw = input.read_raw();

    uint16_t clean = median.add(raw);          // Remove spikes first
    uint16_t smooth = average.add(clean);      // Then smooth
    int32_t slow = lowPass.add(raw);

    float value = calibration.apply(smooth);
    stats.add(value);

    if (report.update(value)) {
        Serial.print("Value: ");
        Serial.print(value);
        Serial.print("  low-pass raw: ");
        Serial.print(slow);
        Serial.print("  distance: ");
        Serial.print(sh_interpolate(TABLE_VOLTS, TABLE_CM, 5, input.to_voltage(smooth)));
        Serial.println(" cm");
    }

    if (stats.count() >= 200) {
        Serial.print("min ");
        Serial.print(stats.minimum());
        Serial.print("  max ");
        Serial.print(stats.maximum());
        Serial.print("  mean ");
        Serial.print(stats.mean());
        Serial.print("  stddev ");
        Serial.println(stats.stddev());
        stats.reset();
    }
    delay(50);
}
