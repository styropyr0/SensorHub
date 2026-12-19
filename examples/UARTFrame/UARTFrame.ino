// Reads a PMS5003 dust sensor: 32-byte frames that start with 0x42 0x4D and
// end with a 16-bit sum. The same calls work for any framed serial sensor.

#include <SensorHubUART.h>

#if defined(__AVR__) || defined(ARDUINO_ARCH_ESP8266)
#include <SoftwareSerial.h>
SoftwareSerial sensorPort(12, 14); // RX, TX
#else
#define sensorPort Serial1
#endif

SensorHubUART sensor(sensorPort);

const uint8_t HEADER[2] = {0x42, 0x4D};
uint8_t frame[32];

void setup() {
    Serial.begin(115200);
    sensorPort.begin(9600);
}

void loop() {
    // Non-blocking: returns true once a whole frame has arrived.
    if (sensor.poll_frame(HEADER, 2, frame, sizeof(frame))) {
        uint16_t expected = ((uint16_t)frame[30] << 8) | frame[31];
        if (SensorHubUART::sum16(frame, 30) != expected) {
            Serial.println("Checksum error");
            return;
        }
        uint16_t pm25 = ((uint16_t)frame[12] << 8) | frame[13];
        uint16_t pm10 = ((uint16_t)frame[14] << 8) | frame[15];
        Serial.print("PM2.5: ");
        Serial.print(pm25);
        Serial.print("  PM10: ");
        Serial.println(pm10);
    }

    // For a sensor that only answers when asked, such as the MH-Z19:
    //   const uint8_t command[9] = {0xFF, 0x01, 0x86, 0, 0, 0, 0, 0, 0x79};
    //   const uint8_t header[2] = {0xFF, 0x86};
    //   uint8_t reply[9];
    //   if (sensor.request(command, 9, header, 2, reply, 9) &&
    //       SensorHubUART::mhz19_checksum(reply) == reply[8]) { ... }
}
