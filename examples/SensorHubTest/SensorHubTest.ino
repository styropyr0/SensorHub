#include <SensorHub.h>

SensorHub sensor(0x77); // Example I2C address, replace it with the actual address of your sensor

void setup() {
    Serial.begin(115200);
    sensor.begin();

    if (sensor.is_sensor_connected()) {
        Serial.println("Sensor detected!");
    } else {
        Serial.print("Sensor not detected, error ");
        Serial.println(sensor.last_error());
    }
}

void loop() {
    uint8_t data;
    if (sensor.i2c_readByte(0x00, &data, 1)) {
        Serial.print("Register 0x00: 0x");
        Serial.println(data, HEX);
    } else {
        Serial.print("Read failed, error ");
        Serial.println(sensor.last_error());
    }
    delay(1000);
}
