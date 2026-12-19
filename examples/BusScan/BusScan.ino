// Lists every device that answers on the I2C bus.

#include <SensorHub.h>

SensorHub hub(0x00); // The address is not used for scanning

void setup() {
    Serial.begin(115200);
    hub.begin();
}

void loop() {
    uint8_t found[16];
    uint8_t count = hub.i2c_scan(found, sizeof(found));

    Serial.print(count);
    Serial.println(" device(s) found");
    for (uint8_t i = 0; i < count && i < sizeof(found); i++) {
        Serial.print("  0x");
        Serial.println(found[i], HEX);
    }
    delay(5000);
}
