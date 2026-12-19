// Finds every DS18B20 on a 1-Wire bus and reads them without blocking.
// Wiring: data pin to pin 4, with a 4.7k resistor from data to VCC.

#include <SensorHubOneWire.h>
#include <SensorHubUtil.h>

SensorHubOneWire bus(4);
SHTimer conversion;

const uint8_t MAX_SENSORS = 4;
uint8_t roms[MAX_SENSORS][8];
uint8_t sensorCount = 0;

void setup() {
    Serial.begin(115200);
    bus.begin();

    while (sensorCount < MAX_SENSORS && bus.search(roms[sensorCount])) {
        Serial.print("Found sensor ");
        for (uint8_t i = 0; i < 8; i++) {
            if (roms[sensorCount][i] < 0x10) Serial.print('0');
            Serial.print(roms[sensorCount][i], HEX);
        }
        Serial.println();
        sensorCount++;
    }
    if (sensorCount == 0) Serial.println("No sensors found");
}

void loop() {
    // Start a conversion on every sensor at once, then come back in 750 ms.
    if (!conversion.running() && bus.ds18b20_start()) {
        conversion.start(750);
    }

    if (conversion.ready()) {
        for (uint8_t i = 0; i < sensorCount; i++) {
            int16_t raw;
            Serial.print("Sensor ");
            Serial.print(i);
            if (bus.ds18b20_read(roms[i], &raw)) {
                Serial.print(": ");
                Serial.print(SensorHubOneWire::ds18b20_celsius(raw));
                Serial.println(" C");
            } else {
                Serial.print(": read failed, error ");
                Serial.println(bus.last_error());
            }
        }
    }

    // The loop is free for other work while the sensors convert.
}
