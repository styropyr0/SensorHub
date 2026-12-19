# SensorHub Library

## Overview
**SensorHub** is a communication and data processing hub for sensors. It wraps the access patterns that sensor drivers need, so a driver can be written without touching `Wire`, `SPI` or pin timing directly, and it adds the processing that usually follows a reading: filtering, calibration, thresholds and statistics.

The library is built for small microcontrollers:
- **No heap.** Nothing is allocated dynamically, buffer sizes are fixed at compile time.
- **Pay for what you use.** Each bus is a separate header and the processing classes are header-only templates, so unused parts are not linked.
- **Integer paths.** Sampling, filters and readings have integer versions, floating point is only used where a sketch asks for it.
- **Non-blocking options.** Slow sensors can be started and polled instead of waiting in `delay()`.

## Modules
| Header | Class | What it does |
| --- | --- | --- |
| `SensorHub.h` | `SensorHub` | I2C registers, bit fields, commands, scan, multiplexer. I2S microphones on ESP32. |
| `SensorHubSPI.h` | `SensorHubSPI` | SPI sensors with the same register calls as I2C. |
| `SensorHubBus.h` | `SensorBus` | The interface both share, for drivers that work over either bus. |
| `SensorHubOneWire.h` | `SensorHubOneWire` | 1-Wire bus, device search, DS18B20. |
| `SensorHubUART.h` | `SensorHubUART` | Framed serial sensors and text lines, with checksums. |
| `SensorHubAnalog.h` | `SensorHubAnalog` | Averaging, median, oversampling, voltage, resistance, thermistors. |
| `SensorHubPulse.h` | `SensorHubPulse` | Pulse counting, frequency, PWM input, data-ready pins. |
| `SensorHubPWM.h` | `SensorHubPWM` | PWM output. |
| `SensorHubDHT.h` | `SensorHubDHT` | DHT11 and DHT22. |
| `SensorHubProcessing.h` | `SH...` classes | Filters, calibration, thresholds, statistics, unit conversion. |
| `SensorHubUtil.h` | `SHTimer`, `SensorHubPower` | Non-blocking waits and switched sensor power. |

## Compatibility
| Board | I2C, SPI, 1-Wire, UART, analog, pulse, DHT, processing | PWM output | I2S |
| --- | --- | --- | --- |
| ESP32, ESP32-S2, ESP32-S3, ESP32-C3, ESP32-C6, ESP32-H2 | Yes | Frequency and resolution selectable | Yes |
| ESP8266 | Yes | Frequency and resolution shared by all pins | No |
| Arduino AVR boards (Uno, Mega, Nano) | Yes | 8-bit, fixed frequency | No |
| Arduino Due and other boards | Yes | 8-bit, fixed frequency | No |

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

### 10. SPI Sensors
```cpp
#include <SensorHubSPI.h>

SensorHubSPI sensor(10, 1000000, SPI_MODE0);  // Chip select pin, clock, mode

sensor.begin();
uint8_t id;
sensor.read8(0xD0, &id);
sensor.update_bits(0xF4, 0x03, 0x01);
```
The register address byte marks a read by setting bit 7, which suits most sensors. Others can be configured:
```cpp
sensor.set_rw_flags(0x00, 0x80);        // MAX31865: bit 7 set means write
sensor.set_rw_flags(0xC0, 0x40, 0x3F);  // LIS3DH: bit 6 enables multi-byte access
sensor.read_raw(data, 4);               // MAX31855: no register address at all
```

### 11. One Driver for I2C and SPI
`SensorHub` and `SensorHubSPI` both implement `SensorBus`. A driver that takes a `SensorBus` reference works over either bus:
```cpp
bool readChipId(SensorBus &bus, uint8_t *id) {
    return bus.read8(0xD0, id);
}

SensorHub i2cSensor(0x76);
SensorHubSPI spiSensor(10);

readChipId(i2cSensor, &id);
readChipId(spiSensor, &id);
```
The shared calls are `read8`, `read_reg`, `read_value`, `write8`, `write16`, `write_reg`, `set_bits`, `clear_bits`, `update_bits`, `read_bits`, `wait_for_bits` and `last_error`.

### 12. Debug Logging
```cpp
sensor.set_debug(&Serial);   // Prints every transaction, nullptr turns it off
```
Output looks like `W F4 : 01` and `R D0 : 60`, with `E` and the error code added on failure. Define `SENSORHUB_NO_DEBUG` in the build flags to remove the logging code completely.

### 13. 1-Wire and DS18B20
```cpp
#include <SensorHubOneWire.h>
#include <SensorHubUtil.h>

SensorHubOneWire bus(4);     // Data pin, with a 4.7k pull-up to VCC
SHTimer conversion;
uint8_t rom[8];

void setup() {
    bus.begin();
    bus.search(rom);         // Call again for the next device
}

void loop() {
    if (!conversion.running() && bus.ds18b20_start()) conversion.start(750);

    int16_t raw;
    if (conversion.ready() && bus.ds18b20_read(rom, &raw)) {
        float celsius = SensorHubOneWire::ds18b20_celsius(raw);
    }
}
```
The conversion runs in the background, the loop is never blocked. `raw` is in 1/16 degree, so integer-only sketches can use it directly. Parasite powered sensors are not supported.

### 14. Framed UART Sensors
```cpp
#include <SensorHubUART.h>

SensorHubUART sensor(Serial1);           // Call Serial1.begin(9600) yourself
const uint8_t HEADER[2] = {0x42, 0x4D};
uint8_t frame[32];

void loop() {
    if (sensor.poll_frame(HEADER, 2, frame, 32)) {     // Non-blocking
        bool valid = SensorHubUART::sum16(frame, 30) == (((uint16_t)frame[30] << 8) | frame[31]);
    }
}
```
`poll_frame()` finds the header in the byte stream and resynchronises after noise. `request()` sends a command and waits for the reply, `poll_line()` collects text lines such as NMEA sentences, and `nmea_valid()` checks their checksum. Use one object for either frames or lines, not both at once.

### 15. Analog Sensors
```cpp
#include <SensorHubAnalog.h>

SensorHubAnalog sensor(A0);               // Board defaults, or (pin, vref, bits)

uint16_t raw = sensor.read_average(16);   // Integer average
uint16_t clean = sensor.read_median(5);   // Spike rejection
uint16_t fine = sensor.read_oversampled(2); // 2 extra bits from 16 samples
float volts = sensor.read_voltage(8);

float ohms = sensor.read_resistance(10000.0f);  // Sensor in a divider with 10k
float celsius = SensorHubAnalog::thermistor_celsius(ohms, 10000.0f, 3950.0f);
```

### 16. Pulses, Frequency and PWM Input
```cpp
#include <SensorHubPulse.h>

SensorHubPulse flow(2);                   // An interrupt capable pin

flow.begin(RISING, INPUT_PULLUP);
flow.set_debounce(2000);                  // Ignore bounce shorter than 2 ms

uint32_t pulses = flow.count();
float hz = flow.frequency();              // From the last period, 0 when stopped
float average = flow.rate();              // Pulses per second since the last call
```
For sensors that encode a value as PWM:
```cpp
SensorHubPulse pwm(3);
pwm.begin_pwm();

float duty = pwm.duty();                  // 0.0 to 1.0
uint32_t high = pwm.high_us();
uint32_t period = pwm.period_us();
```
The interrupt handler only stores timestamps, all maths runs when the sketch asks. `SensorHubPulse::measure_pwm()` measures one cycle on any pin without interrupts. On boards other than ESP32 and ESP8266 up to four pulse objects can be active, raise `SENSORHUB_MAX_INTERRUPTS` (maximum 8) for more.

### 17. Data-Ready Pins
```cpp
SensorHubInterrupt dataReady(2);          // Same class as SensorHubPulse

dataReady.begin(FALLING);

void loop() {
    if (dataReady.triggered()) {
        // The sensor has new data, read it now
    }
}
```

### 18. PWM Output
```cpp
#include <SensorHubPWM.h>

SensorHubPWM heater(9);

heater.begin(1000, 8);        // 1 kHz, 8-bit, where the board supports it
heater.write_permille(250);   // 25.0 %, integer maths only
heater.write_duty(0.25f);     // The same as a fraction
heater.stop();
```

### 19. DHT11 and DHT22
```cpp
#include <SensorHubDHT.h>

SensorHubDHT dht(4, SH_DHT22);

dht.begin();
if (dht.read()) {
    int16_t tenths = dht.temperature_x10();   // 234 means 23.4 C, no float needed
    float celsius = dht.temperature();
    float humidity = dht.humidity();
}
```
`read()` returns the previous result if it is called again within the sensor's minimum interval. Interrupts are off for about 5 ms while the bits are read.

### 20. Processing
```cpp
#include <SensorHubProcessing.h>

SHMovingAverage<uint16_t, 8> average;     // Mean of the last 8 samples
SHMedian<uint16_t, 5> median;             // Middle of the last 5
SHLowPass lowPass(0.1f);                  // Float exponential filter
SHLowPassInt<3> lowPassInt;               // Integer version, factor 1/8

uint16_t smooth = average.add(median.add(raw));
```
Calibration and scaling:
```cpp
SHLinear calibration(0.01f, -40.0f);                 // value = raw * scale + offset
calibration.set_two_point(100, 0.0f, 900, 50.0f);    // Or from two known points
float value = calibration.apply(raw);

float distance = sh_interpolate(tableVolts, tableCm, 5, volts);  // Lookup table
float percent = sh_map(raw, 200, 800, 0, 100);
```
Thresholds, change detection and statistics:
```cpp
SHHysteresis<float> fan(28.0f, 30.0f);    // On at 30, off at 28
if (fan.update(celsius)) { /* fan on */ }

SHChange<float> report(0.5f);             // True only when the value moved by 0.5
if (report.update(celsius)) { /* send it */ }

SHStats stats;
stats.add(celsius);                       // minimum(), maximum(), mean(), stddev()
```
Unit conversion lives in the `SHUnits` namespace: `celsius_to_fahrenheit`, `altitude_m`, `sea_level_hpa`, `dew_point_c`, `hpa_to_inhg`, `ms_to_kmh`, `g_to_ms2` and others.

### 21. Non-Blocking Waits and Sensor Power
```cpp
#include <SensorHubUtil.h>

SHTimer timer;
timer.start(750);                 // Start a wait
if (timer.ready()) { }            // True once when it has passed
if (timer.every(1000)) { }        // True once per second

SensorHubPower power(5, 2000);    // Supply on pin 5, 2 s warm-up
power.begin();
power.on();
if (power.ready()) { /* read the sensor */ power.off(); }
```

## Examples
The `examples` folder contains ready-to-run sketches:
- **SensorHubTest** - connectivity check and a basic register read.
- **BusScan** - lists every device on the I2C bus.
- **RegisterAccess** - multi-byte values, bit fields, polling, retries and CRC.
- **DualBusDriver** - one driver function used over I2C and SPI, with debug logging.
- **OneWireDS18B20** - device search and non-blocking temperature readings.
- **UARTFrame** - PMS5003 frames with checksum, and an MH-Z19 request.
- **AnalogThermistor** - NTC thermistor with smoothing and a hysteresis switch.
- **PulseAndPWM** - pulse counting, frequency, PWM input and PWM output.
- **DHTRead** - DHT22 powered from a pin, with dew point.
- **Processing** - filters, calibration, lookup table, change detection and statistics.
- **I2SMicrophone** - sound level from an I2S microphone (ESP32).

## API Reference
The tables below cover `SensorHub` (I2C and I2S). Every other class is documented in its header file, next to each method.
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
| `SH_ERR_CHECKSUM` | 10 | The received data failed its checksum. |

## Upgrading
- **From 1.1.x:** existing sketches compile unchanged. `SensorHub` now derives from `SensorBus`, which adds about 1 KB of flash to the smallest I2C sketches on AVR.
- **From 1.0.x:** write functions return `bool` instead of `void`. `Wire.begin()` is no longer called in the constructor, it is called by `begin()` or on the first transaction. `SensorHubTemplates.h` no longer needs to be included.

## License
This library is open-source and available under the MIT License.

## Author
Developed by **Saurav Sajeev**.
