// Shows the register helpers: multi-byte values, bit fields, polling,
// error codes and sign extension. Replace the address and the register
// numbers with the ones from your sensor's datasheet.

#include <SensorHub.h>

SensorHub sensor(0x76);

const uint8_t REG_ID = 0xD0;
const uint8_t REG_CTRL = 0xF4;
const uint8_t REG_STATUS = 0xF3;
const uint8_t REG_DATA = 0xF7;

void setup() {
    Serial.begin(115200);

    sensor.begin();
    sensor.set_i2c_clock(400000);
    sensor.set_retries(2); // Repeat a failed transaction up to two more times

    uint8_t id;
    if (!sensor.i2c_readByte(REG_ID, &id, 1)) {
        Serial.print("Sensor not responding, error ");
        Serial.println(sensor.last_error());
        return;
    }
    Serial.print("Chip ID: 0x");
    Serial.println(id, HEX);

    // Replace bits 1:0 of the control register with 0b01, keep the other bits
    sensor.i2c_update_bits(REG_CTRL, 0x03, 0x01);

    // Wait up to 100 ms for the "measuring" bit (bit 3) to clear
    if (!sensor.i2c_wait_for_bits(REG_STATUS, 0x08, 0x00, 100)) {
        Serial.println("Sensor is still busy");
    }
}

void loop() {
    // A 20-bit big-endian value stored left-aligned in three bytes
    uint32_t raw;
    if (sensor.i2c_read_Xbit(REG_DATA, &raw, 20)) {
        Serial.print("Raw: ");
        Serial.print(raw);
        Serial.print("  signed: ");
        Serial.println(SensorHub::sign_extend(raw, 20));
    }

    // Several registers in one transaction
    uint8_t block[6];
    if (sensor.i2c_readByte(REG_DATA, block, sizeof(block))) {
        Serial.print("CRC-8 of the block: 0x");
        Serial.println(SensorHub::crc8(block, sizeof(block)), HEX);
    }

    delay(1000);
}
