// One driver function that works over I2C and over SPI.
// Both SensorHub (I2C) and SensorHubSPI implement SensorBus, so a driver that
// takes a SensorBus reference does not care which bus the sensor is on.

#include <SensorHub.h>
#include <SensorHubSPI.h>

const uint8_t REG_ID = 0xD0;   // Chip ID register of the BME280
const uint8_t REG_CTRL = 0xF4;
const uint8_t REG_DATA = 0xF7;

SensorHub i2cSensor(0x76);
SensorHubSPI spiSensor(10);    // Chip select on pin 10, 1 MHz, mode 0

// The driver: written once, used for both sensors.
void readSensor(SensorBus &bus, const char *name) {
    uint8_t id;
    Serial.print(name);
    if (!bus.read8(REG_ID, &id)) {
        Serial.print(": no answer, error ");
        Serial.println(bus.last_error());
        return;
    }
    Serial.print(": chip ID 0x");
    Serial.print(id, HEX);

    bus.update_bits(REG_CTRL, 0x03, 0x01);   // Set bits 1:0 to 0b01

    uint32_t raw;
    if (bus.read_value(REG_DATA, &raw, 20)) { // 20 bits, big-endian
        Serial.print(", raw ");
        Serial.print(raw);
    }
    Serial.println();
}

void setup() {
    Serial.begin(115200);
    i2cSensor.begin();
    spiSensor.begin();

    // Print every transaction of the SPI sensor, handy while writing a driver.
    spiSensor.set_debug(&Serial);
}

void loop() {
    readSensor(i2cSensor, "I2C");
    readSensor(spiSensor, "SPI");
    delay(2000);
}
