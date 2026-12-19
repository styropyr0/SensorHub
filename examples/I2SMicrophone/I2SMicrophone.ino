// Reads the sound level from an I2S microphone such as the INMP441.
// I2S is available on ESP32 chips that have an I2S peripheral.

#include <SensorHub.h>

#if SENSORHUB_HAS_I2S

const uint8_t PIN_WS = 25;
const uint8_t PIN_BCLK = 26;
const uint8_t PIN_DATA = 27;

SensorHub mic(PIN_WS, PIN_BCLK, PIN_DATA, 16000, I2S_CHANNEL_LEFT);

void setup() {
    Serial.begin(115200);

    // The INMP441 sends 24-bit samples in the top of a 32-bit word
    mic.set_i2s_bits(32);
    mic.set_i2s_shift(8);

    if (!mic.begin()) {
        Serial.println("I2S failed to start");
    }
}

void loop() {
    int32_t peak;
    float rms = mic.i2s_read_rms(1024, &peak);

    if (rms < 0) {
        Serial.print("Read failed, error ");
        Serial.println(mic.last_error());
    } else {
        Serial.print("RMS: ");
        Serial.print(rms);
        Serial.print("  peak: ");
        Serial.println(peak);
    }
    delay(200);
}

#else

void setup() {
    Serial.begin(115200);
    Serial.println("This board has no I2S support in SensorHub.");
}

void loop() {}

#endif
