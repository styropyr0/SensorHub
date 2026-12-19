# SensorHub Library

## Overview
**SensorHub** is a core communication and data processing hub for I2C and I2S sensors. It wraps the access patterns that sensor drivers need, so a driver can be written without touching `Wire` directly: register reads and writes, big and little-endian values, bit-field updates, 16-bit register addresses, command style sensors, CRC checks, bus scanning and I2C multiplexers. On ESP32 chips it can also read I2S microphones.

## Features
- **I2C**
  - Single and multi-byte register reads and writes.
  - Big-endian and little-endian values of any bit width.
  - Bit-field helpers: set, clear, update, read and wait for bits.
  - 8-bit and 16-bit register addresses, and raw access for sensors without registers.
  - 16-bit command sensors (Sensirion style) with a delay before the response.
  - Any `TwoWire` bus (`Wire`, `Wire1`, ...), custom pins on ESP32 and ESP8266, clock and timeout settings.
  - Error codes, automatic retries and a choice of repeated START or STOP between write and read.
  - Bus scanner, connectivity check and TCA9548A multiplexer support.
- **Helpers**
  - Sign extension for 12, 14, 20-bit and other two's complement values.
  - CRC-8 and CRC-16.
- **I2S (ESP32 chips with an I2S peripheral)**
  - Master receive mode for I2S microphones such as the INMP441.
  - Left, right or stereo, 16 or 32-bit samples, configurable sampling rate and port.
  - Raw bytes, samples, or a ready-made RMS and peak level.

## Compatibility
| Board | I2C | I2S |
| --- | --- | --- |
| ESP32, ESP32-S2, ESP32-S3, ESP32-C3, ESP32-C6, ESP32-H2 | Yes | Yes |
| ESP8266 | Yes | No |
| Arduino AVR boards (Uno, Mega, Nano) | Yes | No |
| Arduino Due and other boards with a `Wire` library | Yes | No |

On arduino-esp32 3.x the current ESP-IDF I2S driver is used. On arduino-esp32 2.x the legacy driver is used.

## Installation
1. Download the repository or clone it:
   ```sh
   git clone https://github.com/styropyr0/SensorHub.git
   ```
2. Copy the `SensorHub` folder into your Arduino libraries directory:
   ```
   Documents/Arduino/libraries/
   ```
3. Restart the Arduino IDE.
4. Include the library in your code:
   ```cpp
   #include <SensorHub.h>
   ```

## Usage
### 1. Initialize an I2C Sensor
```cpp
#include <SensorHub.h>

SensorHub sensor(0x40);  // Example I2C address

void setup() {
    Serial.begin(115200);
    sensor.begin();
    if (sensor.is_sensor_connected()) {
        Serial.println("Sensor connected!");
    } else {
        Serial.println("Sensor not found.");
    }
}

void loop() {
    // Add sensor reading logic here
}
```

`begin()` starts the default `Wire` bus. Other ways to start:
```cpp
sensor.begin(Wire1);                 // A different bus
sensor.begin(Wire, 21, 22, 400000);  // Custom SDA, SCL and clock (ESP32, ESP8266)
sensor.begin(Wire, false);           // The sketch already called Wire.begin()
```
If `begin()` is never called, the bus is started on the first transaction, so sketches written for older versions keep working. If your sketch sets up `Wire` itself (custom pins or clock), call `sensor.begin(Wire, false)` so those settings are left alone.

### 2. Writing Data to an I2C Register
```cpp
sensor.i2c_execute(0x01, 0xFF);            // One byte
sensor.i2c_execute_16bit(0x01, 0x1234);    // 16 bits, high byte first
sensor.i2c_execute_16bit_LE(0x01, 0x1234); // 16 bits, low byte first

uint8_t config[3] = {0x10, 0x20, 0x30};
sensor.i2c_write(0x01, config, 3);         // Several bytes
```
Every write returns `true` if the device acknowledged it.

### 3. Reading Data from an I2C Register
```cpp
uint8_t data;
if (sensor.i2c_readByte(0x02, &data, 1)) {
    Serial.println(data, HEX);
} else {
    Serial.println(sensor.last_error());
}
```

### 4. Reading Multi-Byte Data
```cpp
uint16_t value;
sensor.i2c_read_Xbit_LE(0x03, &value, 16); // Little-endian
sensor.i2c_read_Xbit(0x03, &value, 16);    // Big-endian

uint32_t raw;
sensor.i2c_read_Xbit(0xF7, &raw, 20);      // 20 bits, left-aligned in 3 bytes
int32_t signedValue = SensorHub::sign_extend(raw, 20);
```
When the bit count is not a multiple of 8, the value is read from the whole bytes and shifted right, which suits sensors that store it left-aligned.

### 5. Bit Fields
```cpp
sensor.i2c_set_bits(0x20, 0x80);                   // Set bit 7
sensor.i2c_clear_bits(0x20, 0x01);                 // Clear bit 0
sensor.i2c_update_bits(0x20, 0x0C, 0x08);          // Replace bits 3:2 with 0b10
sensor.i2c_wait_for_bits(0x27, 0x08, 0x08, 100);   // Wait up to 100 ms for bit 3
```

### 6. Sensors Without Register Addresses
```cpp
uint8_t response[6];
sensor.i2c_command_read(0x2400, response, 6, 15);  // Command, wait 15 ms, read
if (SensorHub::crc8(response, 2) == response[2]) {
    // The first word is valid
}
```
`i2c_write_raw()` and `i2c_read_raw()` send and receive bytes with no register address, and `i2c_read_reg16()` / `i2c_write_reg16()` handle 16-bit register addresses.

### 7. Reliability Settings
```cpp
sensor.set_retries(2);              // Repeat a failed transaction twice
sensor.set_i2c_clock(400000);       // Fast mode
sensor.set_i2c_timeout(50);         // Bus timeout in ms, where the core supports it
sensor.set_i2c_mode(SH_I2C_STOP);   // STOP instead of repeated START before reading
```

### 8. Scanning the Bus and Using a Multiplexer
```cpp
uint8_t found[16];
uint8_t count = sensor.i2c_scan(found, sizeof(found));

sensor.set_i2c_mux(0x70, 3);        // Reach the sensor through TCA9548A channel 3
```

### 9. Using I2S-Based Sensors (ESP32 Only)
```cpp
#include <SensorHub.h>

SensorHub mic(25, 26, 27, 16000, I2S_CHANNEL_LEFT); // WS, BCLK, DATA, rate, channel

void setup() {
    Serial.begin(115200);
    mic.set_i2s_bits(32);  // The INMP441 sends 24-bit samples in a 32-bit word
    mic.set_i2s_shift(8);  // Drop the 8 unused low bits
    mic.begin();
}

void loop() {
    int32_t samples[256];
    size_t count = mic.i2s_read_samples(samples, 256);

    int32_t peak;
    float rms = mic.i2s_read_rms(1024, &peak);
    Serial.println(rms);
}
```
Guard I2S code with `#if SENSORHUB_HAS_I2S` if the sketch must also build for boards without I2S.

## Examples
The `examples` folder contains ready-to-run sketches:
- **SensorHubTest** - connectivity check and a basic register read.
- **BusScan** - lists every device on the I2C bus.
- **RegisterAccess** - multi-byte values, bit fields, polling, retries and CRC.
- **I2SMicrophone** - sound level from an I2S microphone (ESP32).

## API Reference
### Constructors
```cpp
SensorHub(uint8_t addr);
SensorHub(uint8_t ws, uint8_t bclock, uint8_t data, uint32_t samplingRate, uint8_t channel); // I2S
```
`channel` is `I2S_CHANNEL_LEFT`, `I2S_CHANNEL_RIGHT` or `I2S_CHANNEL_STEREO`.

### Setup
| Method | Description |
| --- | --- |
| `bool begin()` | Starts `Wire`, or the I2S driver for an I2S object. |
| `bool begin(TwoWire &bus, bool initBus = true)` | Uses another bus. Pass `false` if the sketch already started it. |
| `bool begin(TwoWire &bus, int sda, int scl, uint32_t frequency = 0)` | Custom pins (ESP32, ESP8266). |
| `void set_i2c_clock(uint32_t frequency)` | Bus clock in Hz. |
| `void set_i2c_timeout(uint16_t timeoutMs)` | Bus timeout, on cores that support it. |
| `void set_i2c_mode(uint8_t mode)` | `SH_I2C_REPEATED_START` (default) or `SH_I2C_STOP`. |
| `void set_retries(uint8_t retries)` | Extra attempts after a failed transaction. |
| `void set_address(uint8_t addr)` / `uint8_t get_address()` | Changes or returns the device address. |
| `void set_i2c_mux(uint8_t muxAddr, uint8_t channel)` | Selects a TCA9548A channel before each transaction. `0` disables. |
| `uint8_t last_error()` | Result of the most recent operation. |

### I2C Writes
| Method | Description |
| --- | --- |
| `bool i2c_execute(uint8_t reg, uint8_t data)` | Writes one byte. |
| `bool i2c_execute_16bit(uint8_t reg, uint16_t data)` | Writes 16 bits, high byte first. |
| `bool i2c_execute_16bit_LE(uint8_t reg, uint16_t data)` | Writes 16 bits, low byte first. |
| `bool i2c_write(uint8_t reg, const uint8_t *data, uint8_t length)` | Writes several bytes. |
| `bool i2c_write_reg16(uint16_t reg, const uint8_t *data, uint8_t length)` | Writes to a 16-bit register address. |
| `bool i2c_write_raw(const uint8_t *data, uint8_t length, bool stop = true)` | Writes bytes with no register address. |
| `bool i2c_command(uint16_t command)` | Sends a 16-bit command. |

### I2C Reads
| Method | Description |
| --- | --- |
| `bool i2c_readByte(uint8_t reg, uint8_t *data, uint8_t length)` | Reads bytes. Also accepts `int8_t *`. |
| `bool i2c_read_Xbit(uint8_t reg, T *data, uint8_t length)` | Reads a big-endian value of `length` bits. |
| `bool i2c_read_Xbit_LE(uint8_t reg, T *data, uint8_t length)` | Reads a little-endian value of `length` bits. |
| `bool i2c_read_reg16(uint16_t reg, uint8_t *data, uint8_t length)` | Reads from a 16-bit register address. |
| `bool i2c_read_raw(uint8_t *data, uint8_t length)` | Reads bytes with no register address. |
| `bool i2c_command_read(uint16_t command, uint8_t *data, uint8_t length, uint16_t delayMs = 0)` | Command, delay, read. |
| `bool i2c_read_chunked(uint8_t reg, uint8_t *data, uint16_t length, uint8_t chunk = 0)` | Reads a block larger than the Wire buffer in several transactions. The device must auto-increment its register address. |

A single transaction is limited by the Wire buffer of the board (32 bytes on AVR). Longer reads fail with `SH_ERR_SHORT_READ`, use `i2c_read_chunked()` for those.

### Bit Fields
| Method | Description |
| --- | --- |
| `bool i2c_set_bits(uint8_t reg, uint8_t mask)` | Sets the masked bits. |
| `bool i2c_clear_bits(uint8_t reg, uint8_t mask)` | Clears the masked bits. |
| `bool i2c_update_bits(uint8_t reg, uint8_t mask, uint8_t value)` | Replaces the masked bits. |
| `bool i2c_read_bits(uint8_t reg, uint8_t mask, uint8_t *value)` | Reads the masked bits. |
| `bool i2c_wait_for_bits(uint8_t reg, uint8_t mask, uint8_t value, uint32_t timeoutMs, uint16_t pollMs = 1)` | Polls until the masked bits equal `value`. |

### Bus
| Method | Description |
| --- | --- |
| `bool is_sensor_connected()` | True if the sensor acknowledges its address. |
| `uint8_t i2c_scan(uint8_t *found, uint8_t maxCount)` | Scans 0x08 to 0x77 and returns the number of devices. |
| `bool startTransmission(uint8_t reg)` | Sends a register address with no data. |

### Helpers
| Method | Description |
| --- | --- |
| `static int32_t sign_extend(uint32_t value, uint8_t bits)` | Converts a two's complement value of `bits` width. |
| `static uint8_t crc8(const uint8_t *data, size_t length, uint8_t polynomial = 0x31, uint8_t init = 0xFF)` | CRC-8, MSB first. Defaults match Sensirion sensors. |
| `static uint16_t crc16(const uint8_t *data, size_t length, uint16_t polynomial = 0x1021, uint16_t init = 0xFFFF)` | CRC-16, MSB first. Defaults are CCITT-FALSE. |

### I2S (ESP32 Only)
| Method | Description |
| --- | --- |
| `bool set_i2s_bits(uint8_t bits)` | 16 or 32 (default). Call before `begin()`. |
| `void set_i2s_port(uint8_t port)` | I2S peripheral number. Call before `begin()`. |
| `void set_i2s_shift(uint8_t shift)` | Right shift applied to every sample. |
| `bool i2s_begin()` / `void i2s_end()` | Starts and stops the driver. `begin()` also starts it. |
| `size_t i2s_read_bytes(void *buffer, size_t bytes, uint32_t timeoutMs = 1000)` | Reads raw bytes. |
| `size_t i2s_read_samples(int32_t *samples, size_t count, uint32_t timeoutMs = 1000)` | Reads samples, interleaved left first in stereo. |
| `float i2s_read_rms(size_t count = 256, int32_t *peak = nullptr, uint32_t timeoutMs = 1000)` | RMS level with the DC offset removed, negative on failure. |

### Error Codes
| Code | Value | Meaning |
| --- | --- | --- |
| `SH_OK` | 0 | Success. |
| `SH_ERR_DATA_TOO_LONG` | 1 | Data does not fit in the Wire buffer. |
| `SH_ERR_NACK_ADDR` | 2 | No device acknowledged the address. |
| `SH_ERR_NACK_DATA` | 3 | The device rejected a data byte. |
| `SH_ERR_OTHER` | 4 | Other bus error. |
| `SH_ERR_TIMEOUT` | 5 | The bus or the operation timed out. |
| `SH_ERR_SHORT_READ` | 6 | Fewer bytes than requested were returned. |
| `SH_ERR_INVALID_ARG` | 7 | An argument was out of range. |
| `SH_ERR_WRONG_MODE` | 8 | I2C call on an I2S object, or the other way round. |
| `SH_ERR_I2S` | 9 | The I2S driver reported an error. |

## Upgrading from 1.0.x
- Existing sketches compile unchanged. Write functions now return `bool` instead of `void`.
- `Wire.begin()` is no longer called in the constructor. It is called by `begin()`, or on the first transaction.
- `SensorHubTemplates.h` no longer needs to be included separately.
- I2S is enabled on all ESP32 chips with an I2S peripheral and now reads data.

## License
This library is open-source and available under the MIT License.

## Author
Developed by **Saurav Sajeev**.
