#include "SensorHub.h"

#if SENSORHUB_HAS_I2S
#include <math.h>
#endif

SensorHub::SensorHub(uint8_t addr) : ADDR(addr)
{
    mode = BUS_I2C;
}

#if SENSORHUB_HAS_I2S
SensorHub::SensorHub(uint8_t ws, uint8_t bclock, uint8_t data, uint32_t samplingRate, uint8_t channel)
{
    this->ws = ws;
    this->bclock = bclock;
    this->data = data;
    this->samplingRate = samplingRate;
    this->channel = channel > I2S_CHANNEL_STEREO ? I2S_CHANNEL_LEFT : channel;
    mode = BUS_I2S;
}
#endif

SensorHub::~SensorHub()
{
#if SENSORHUB_HAS_I2S
    i2s_end();
#endif
}

// ---------------------------------------------------------------------- setup

bool SensorHub::begin()
{
#if SENSORHUB_HAS_I2S
    if (mode == BUS_I2S)
        return i2s_begin();
#endif
    return begin(*wire, true);
}

bool SensorHub::begin(TwoWire &bus, bool initBus)
{
    if (mode != BUS_I2C)
    {
        lastError = SH_ERR_WRONG_MODE;
        return false;
    }
    wire = &bus;
    bool ok = true;
    if (initBus)
    {
#if defined(ARDUINO_ARCH_ESP32)
        ok = bus.begin();
#else
        bus.begin();
#endif
    }
    started = ok;
    lastError = ok ? SH_OK : SH_ERR_OTHER;
    return ok;
}

#if defined(ARDUINO_ARCH_ESP32) || defined(ARDUINO_ARCH_ESP8266)
bool SensorHub::begin(TwoWire &bus, int sda, int scl, uint32_t frequency)
{
    if (mode != BUS_I2C)
    {
        lastError = SH_ERR_WRONG_MODE;
        return false;
    }
    wire = &bus;
    bool ok = true;
#if defined(ARDUINO_ARCH_ESP32)
    ok = bus.begin(sda, scl, frequency);
#else
    bus.begin(sda, scl);
    if (frequency)
        bus.setClock(frequency);
#endif
    started = ok;
    lastError = ok ? SH_OK : SH_ERR_OTHER;
    return ok;
}
#endif

void SensorHub::set_i2c_clock(uint32_t frequency)
{
    if (prepareI2C())
        wire->setClock(frequency);
}

void SensorHub::set_i2c_timeout(uint16_t timeoutMs)
{
#if defined(ARDUINO_ARCH_ESP32)
    wire->setTimeOut(timeoutMs);
#elif defined(WIRE_HAS_TIMEOUT)
    wire->setWireTimeout((uint32_t)timeoutMs * 1000UL, true);
#else
    (void)timeoutMs;
#endif
}

void SensorHub::set_i2c_mode(uint8_t mode)
{
    i2cMode = mode == SH_I2C_STOP ? SH_I2C_STOP : SH_I2C_REPEATED_START;
}

void SensorHub::set_retries(uint8_t retries)
{
    this->retries = retries;
}

void SensorHub::set_address(uint8_t addr)
{
    ADDR = addr;
}

uint8_t SensorHub::get_address() const
{
    return ADDR;
}

void SensorHub::set_i2c_mux(uint8_t muxAddr, uint8_t channel)
{
    this->muxAddr = muxAddr;
    muxChannel = channel & 0x07;
}

uint8_t SensorHub::last_error() const
{
    return lastError;
}

// ------------------------------------------------------------------ internals

static inline uint8_t wireError(uint8_t code)
{
    return code > SH_ERR_TIMEOUT ? (uint8_t)SH_ERR_OTHER : code;
}

bool SensorHub::prepareI2C()
{
    if (mode != BUS_I2C)
    {
        lastError = SH_ERR_WRONG_MODE;
        return false;
    }
    if (!started && !begin(*wire, true))
        return false;

    if (muxAddr)
    {
        wire->beginTransmission(muxAddr);
        wire->write((uint8_t)(1 << muxChannel));
        uint8_t result = wire->endTransmission();
        if (result)
        {
            lastError = wireError(result);
            return false;
        }
    }
    return true;
}

bool SensorHub::writeBytes(const uint8_t *prefix, uint8_t prefixLength, const uint8_t *data, uint8_t length, bool stop)
{
    if ((prefixLength && prefix == nullptr) || (length && data == nullptr))
    {
        lastError = SH_ERR_INVALID_ARG;
        return false;
    }
    if (!prepareI2C())
        return false;

    uint8_t attempt = 0;
    do
    {
        size_t written = 0;
        wire->beginTransmission(ADDR);
        if (prefixLength)
            written += wire->write(prefix, prefixLength);
        if (length)
            written += wire->write(data, length);
        uint8_t result = wire->endTransmission(stop);

        if (written != (size_t)prefixLength + length)
        {
            // The payload does not fit in the Wire buffer, retrying cannot help.
            lastError = SH_ERR_DATA_TOO_LONG;
            return false;
        }
        if (result == 0)
        {
            lastError = SH_OK;
            return true;
        }
        lastError = wireError(result);
    } while (attempt++ < retries);

    return false;
}

bool SensorHub::readBytes(const uint8_t *prefix, uint8_t prefixLength, uint8_t *data, uint8_t length)
{
    if (data == nullptr || length == 0 || (prefixLength && prefix == nullptr))
    {
        lastError = SH_ERR_INVALID_ARG;
        return false;
    }
    if (!prepareI2C())
        return false;

    uint8_t attempt = 0;
    do
    {
        if (prefixLength)
        {
            wire->beginTransmission(ADDR);
            wire->write(prefix, prefixLength);
            uint8_t result = wire->endTransmission(i2cMode == SH_I2C_STOP);
            if (result)
            {
                lastError = wireError(result);
                continue;
            }
        }

        uint8_t received = (uint8_t)wire->requestFrom(ADDR, length);
        if (received >= length && wire->available() >= length)
        {
            for (uint8_t i = 0; i < length; i++)
                data[i] = wire->read();
            lastError = SH_OK;
            return true;
        }

        while (wire->available())
            wire->read();
        lastError = received == 0 ? SH_ERR_NACK_ADDR : SH_ERR_SHORT_READ;
    } while (attempt++ < retries);

    return false;
}

// --------------------------------------------------------------------- writes

bool SensorHub::i2c_execute(uint8_t reg, uint8_t data)
{
    return writeBytes(&reg, 1, &data, 1, true);
}

bool SensorHub::i2c_execute_16bit(uint8_t reg, uint16_t data)
{
    uint8_t bytes[2] = {(uint8_t)(data >> 8), (uint8_t)(data & 0xFF)};
    return writeBytes(&reg, 1, bytes, 2, true);
}

bool SensorHub::i2c_execute_16bit_LE(uint8_t reg, uint16_t data)
{
    uint8_t bytes[2] = {(uint8_t)(data & 0xFF), (uint8_t)(data >> 8)};
    return writeBytes(&reg, 1, bytes, 2, true);
}

bool SensorHub::i2c_write(uint8_t reg, const uint8_t *data, uint8_t length)
{
    return writeBytes(&reg, 1, data, length, true);
}

bool SensorHub::i2c_write_reg16(uint16_t reg, const uint8_t *data, uint8_t length)
{
    uint8_t prefix[2] = {(uint8_t)(reg >> 8), (uint8_t)(reg & 0xFF)};
    return writeBytes(prefix, 2, data, length, true);
}

bool SensorHub::i2c_write_raw(const uint8_t *data, uint8_t length, bool stop)
{
    return writeBytes(nullptr, 0, data, length, stop);
}

bool SensorHub::i2c_command(uint16_t command)
{
    uint8_t bytes[2] = {(uint8_t)(command >> 8), (uint8_t)(command & 0xFF)};
    return writeBytes(nullptr, 0, bytes, 2, true);
}

// ---------------------------------------------------------------------- reads

bool SensorHub::i2c_readByte(uint8_t reg, uint8_t *const data, uint8_t length)
{
    return readBytes(&reg, 1, data, length);
}

bool SensorHub::i2c_readByte(uint8_t reg, int8_t *const data, uint8_t length)
{
    return readBytes(&reg, 1, (uint8_t *)data, length);
}

bool SensorHub::i2c_read_reg16(uint16_t reg, uint8_t *const data, uint8_t length)
{
    uint8_t prefix[2] = {(uint8_t)(reg >> 8), (uint8_t)(reg & 0xFF)};
    return readBytes(prefix, 2, data, length);
}

bool SensorHub::i2c_read_raw(uint8_t *const data, uint8_t length)
{
    return readBytes(nullptr, 0, data, length);
}

bool SensorHub::i2c_command_read(uint16_t command, uint8_t *const data, uint8_t length, uint16_t delayMs)
{
    if (!i2c_command(command))
        return false;
    if (delayMs)
        delay(delayMs);
    return readBytes(nullptr, 0, data, length);
}

bool SensorHub::i2c_read_chunked(uint8_t reg, uint8_t *const data, uint16_t length, uint8_t chunk)
{
    if (data == nullptr || length == 0)
    {
        lastError = SH_ERR_INVALID_ARG;
        return false;
    }
    if (chunk == 0)
        chunk = SENSORHUB_I2C_BUFFER > 255 ? 255 : SENSORHUB_I2C_BUFFER;

    uint16_t done = 0;
    while (done < length)
    {
        uint16_t left = length - done;
        uint8_t now = left > chunk ? chunk : (uint8_t)left;
        uint8_t current = (uint8_t)(reg + done);
        if (!readBytes(&current, 1, data + done, now))
            return false;
        done += now;
    }
    return true;
}

// ----------------------------------------------------------------- bit fields

bool SensorHub::i2c_update_bits(uint8_t reg, uint8_t mask, uint8_t value)
{
    uint8_t current;
    if (!readBytes(&reg, 1, &current, 1))
        return false;
    uint8_t updated = (current & ~mask) | (value & mask);
    if (updated == current)
        return true;
    return writeBytes(&reg, 1, &updated, 1, true);
}

bool SensorHub::i2c_set_bits(uint8_t reg, uint8_t mask)
{
    return i2c_update_bits(reg, mask, mask);
}

bool SensorHub::i2c_clear_bits(uint8_t reg, uint8_t mask)
{
    return i2c_update_bits(reg, mask, 0);
}

bool SensorHub::i2c_read_bits(uint8_t reg, uint8_t mask, uint8_t *const value)
{
    uint8_t current;
    if (value == nullptr)
    {
        lastError = SH_ERR_INVALID_ARG;
        return false;
    }
    if (!readBytes(&reg, 1, &current, 1))
        return false;
    *value = current & mask;
    return true;
}

bool SensorHub::i2c_wait_for_bits(uint8_t reg, uint8_t mask, uint8_t value, uint32_t timeoutMs, uint16_t pollMs)
{
    uint32_t start = millis();
    for (;;)
    {
        uint8_t current;
        if (!readBytes(&reg, 1, &current, 1))
            return false;
        if ((current & mask) == (value & mask))
            return true;
        if (millis() - start >= timeoutMs)
        {
            lastError = SH_ERR_TIMEOUT;
            return false;
        }
        delay(pollMs);
    }
}

// ------------------------------------------------------------------------ bus

bool SensorHub::is_sensor_connected()
{
    if (!prepareI2C())
        return false;
    wire->beginTransmission(ADDR);
    uint8_t result = wire->endTransmission();
    lastError = wireError(result);
    return result == 0;
}

uint8_t SensorHub::i2c_scan(uint8_t *found, uint8_t maxCount)
{
    if (!prepareI2C())
        return 0;

    uint8_t count = 0;
    for (uint8_t address = 0x08; address <= 0x77; address++)
    {
        wire->beginTransmission(address);
        if (wire->endTransmission() == 0)
        {
            if (found != nullptr && count < maxCount)
                found[count] = address;
            count++;
        }
    }
    lastError = SH_OK;
    return count;
}

bool SensorHub::startTransmission(uint8_t reg)
{
    return writeBytes(&reg, 1, nullptr, 0, i2cMode == SH_I2C_STOP);
}

// -------------------------------------------------------------------- helpers

int32_t SensorHub::sign_extend(uint32_t value, uint8_t bits)
{
    if (bits == 0 || bits >= 32)
        return (int32_t)value;
    uint32_t sign = 1UL << (bits - 1);
    value &= (1UL << bits) - 1;
    return (int32_t)((value ^ sign) - sign);
}

uint8_t SensorHub::crc8(const uint8_t *data, size_t length, uint8_t polynomial, uint8_t init)
{
    uint8_t crc = init;
    for (size_t i = 0; i < length; i++)
    {
        crc ^= data[i];
        for (uint8_t bit = 0; bit < 8; bit++)
            crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ polynomial) : (uint8_t)(crc << 1);
    }
    return crc;
}

uint16_t SensorHub::crc16(const uint8_t *data, size_t length, uint16_t polynomial, uint16_t init)
{
    uint16_t crc = init;
    for (size_t i = 0; i < length; i++)
    {
        crc ^= (uint16_t)data[i] << 8;
        for (uint8_t bit = 0; bit < 8; bit++)
            crc = (crc & 0x8000) ? (uint16_t)((crc << 1) ^ polynomial) : (uint16_t)(crc << 1);
    }
    return crc;
}

// ------------------------------------------------------------------------ I2S

#if SENSORHUB_HAS_I2S

bool SensorHub::set_i2s_bits(uint8_t bits)
{
    if (bits != 16 && bits != 32)
    {
        lastError = SH_ERR_INVALID_ARG;
        return false;
    }
    i2sBits = bits;
    return true;
}

void SensorHub::set_i2s_port(uint8_t port)
{
    i2sPort = port;
}

void SensorHub::set_i2s_shift(uint8_t shift)
{
    i2sShift = shift > 31 ? 31 : shift;
}

bool SensorHub::i2s_begin()
{
    if (mode != BUS_I2S)
    {
        lastError = SH_ERR_WRONG_MODE;
        return false;
    }
    if (started)
        return true;

    bool stereo = channel == I2S_CHANNEL_STEREO;

#if SENSORHUB_I2S_NEW_DRIVER
    i2s_chan_config_t channelConfig = I2S_CHANNEL_DEFAULT_CONFIG((i2s_port_t)i2sPort, I2S_ROLE_MASTER);
    i2s_chan_handle_t rx = nullptr;
    if (i2s_new_channel(&channelConfig, nullptr, &rx) != ESP_OK)
    {
        lastError = SH_ERR_I2S;
        return false;
    }

    i2s_std_clk_config_t clock = I2S_STD_CLK_DEFAULT_CONFIG(samplingRate);
    // The driver macro does not parenthesise its arguments, so pass plain variables.
    i2s_data_bit_width_t width = i2sBits == 16 ? I2S_DATA_BIT_WIDTH_16BIT : I2S_DATA_BIT_WIDTH_32BIT;
    i2s_slot_mode_t slotMode = stereo ? I2S_SLOT_MODE_STEREO : I2S_SLOT_MODE_MONO;
    i2s_std_slot_config_t slot = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(width, slotMode);
    slot.slot_mask = stereo ? I2S_STD_SLOT_BOTH
                            : (channel == I2S_CHANNEL_RIGHT ? I2S_STD_SLOT_RIGHT : I2S_STD_SLOT_LEFT);

    i2s_std_config_t config = {};
    config.clk_cfg = clock;
    config.slot_cfg = slot;
    config.gpio_cfg.mclk = I2S_GPIO_UNUSED;
    config.gpio_cfg.bclk = (gpio_num_t)bclock;
    config.gpio_cfg.ws = (gpio_num_t)ws;
    config.gpio_cfg.dout = I2S_GPIO_UNUSED;
    config.gpio_cfg.din = (gpio_num_t)data;

    if (i2s_channel_init_std_mode(rx, &config) != ESP_OK || i2s_channel_enable(rx) != ESP_OK)
    {
        i2s_del_channel(rx);
        lastError = SH_ERR_I2S;
        return false;
    }
    i2sHandle = rx;
#else
    i2s_config_t config = {};
    config.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX);
    config.sample_rate = samplingRate;
    config.bits_per_sample = i2sBits == 16 ? I2S_BITS_PER_SAMPLE_16BIT : I2S_BITS_PER_SAMPLE_32BIT;
    config.channel_format = stereo ? I2S_CHANNEL_FMT_RIGHT_LEFT
                                   : (channel == I2S_CHANNEL_RIGHT ? I2S_CHANNEL_FMT_ONLY_RIGHT : I2S_CHANNEL_FMT_ONLY_LEFT);
    config.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    config.intr_alloc_flags = 0;
    config.dma_buf_count = 4;
    config.dma_buf_len = 256;
    config.use_apll = false;

    if (i2s_driver_install((i2s_port_t)i2sPort, &config, 0, nullptr) != ESP_OK)
    {
        lastError = SH_ERR_I2S;
        return false;
    }

    i2s_pin_config_t pins = {};
    pins.mck_io_num = I2S_PIN_NO_CHANGE;
    pins.bck_io_num = bclock;
    pins.ws_io_num = ws;
    pins.data_out_num = I2S_PIN_NO_CHANGE;
    pins.data_in_num = data;

    if (i2s_set_pin((i2s_port_t)i2sPort, &pins) != ESP_OK)
    {
        i2s_driver_uninstall((i2s_port_t)i2sPort);
        lastError = SH_ERR_I2S;
        return false;
    }
#endif

    started = true;
    lastError = SH_OK;
    return true;
}

void SensorHub::i2s_end()
{
    if (mode != BUS_I2S || !started)
        return;

#if SENSORHUB_I2S_NEW_DRIVER
    i2s_chan_handle_t rx = (i2s_chan_handle_t)i2sHandle;
    i2s_channel_disable(rx);
    i2s_del_channel(rx);
    i2sHandle = nullptr;
#else
    i2s_driver_uninstall((i2s_port_t)i2sPort);
#endif
    started = false;
}

size_t SensorHub::i2s_read_bytes(void *buffer, size_t bytes, uint32_t timeoutMs)
{
    if (buffer == nullptr || bytes == 0)
    {
        lastError = SH_ERR_INVALID_ARG;
        return 0;
    }
    if (!i2s_begin())
        return 0;

    size_t received = 0;
#if SENSORHUB_I2S_NEW_DRIVER
    esp_err_t result = i2s_channel_read((i2s_chan_handle_t)i2sHandle, buffer, bytes, &received, timeoutMs);
#else
    esp_err_t result = ::i2s_read((i2s_port_t)i2sPort, buffer, bytes, &received, pdMS_TO_TICKS(timeoutMs));
#endif

    if (result == ESP_OK && received == bytes)
        lastError = SH_OK;
    else if (result == ESP_OK || result == ESP_ERR_TIMEOUT)
        lastError = SH_ERR_TIMEOUT;
    else
        lastError = SH_ERR_I2S;
    return received;
}

size_t SensorHub::i2s_read_samples(int32_t *samples, size_t count, uint32_t timeoutMs)
{
    if (samples == nullptr || count == 0)
    {
        lastError = SH_ERR_INVALID_ARG;
        return 0;
    }

    size_t done = 0;
    if (i2sBits == 16)
    {
        int16_t chunk[64];
        while (done < count)
        {
            size_t want = count - done;
            if (want > 64)
                want = 64;
            size_t got = i2s_read_bytes(chunk, want * sizeof(int16_t), timeoutMs) / sizeof(int16_t);
            for (size_t i = 0; i < got; i++)
                samples[done + i] = (int32_t)chunk[i] >> i2sShift;
            done += got;
            if (got < want)
                break;
        }
    }
    else
    {
        done = i2s_read_bytes(samples, count * sizeof(int32_t), timeoutMs) / sizeof(int32_t);
        if (i2sShift)
            for (size_t i = 0; i < done; i++)
                samples[i] >>= i2sShift;
    }
    return done;
}

float SensorHub::i2s_read_rms(size_t count, int32_t *peak, uint32_t timeoutMs)
{
    if (count == 0)
    {
        lastError = SH_ERR_INVALID_ARG;
        return -1.0f;
    }

    // Running sums let the DC offset be removed without storing every sample.
    double sum = 0, sumSquares = 0;
    int32_t lowest = INT32_MAX, highest = INT32_MIN;
    int32_t chunk[64];
    size_t done = 0;

    while (done < count)
    {
        size_t want = count - done;
        if (want > 64)
            want = 64;
        size_t got = i2s_read_samples(chunk, want, timeoutMs);
        for (size_t i = 0; i < got; i++)
        {
            double sample = chunk[i];
            sum += sample;
            sumSquares += sample * sample;
            if (chunk[i] < lowest)
                lowest = chunk[i];
            if (chunk[i] > highest)
                highest = chunk[i];
        }
        done += got;
        if (got < want)
            break;
    }

    if (done == 0)
        return -1.0f;

    double mean = sum / done;
    double variance = sumSquares / done - mean * mean;
    if (peak != nullptr)
    {
        double above = highest - mean, below = mean - lowest;
        *peak = (int32_t)(above > below ? above : below);
    }
    return variance > 0 ? (float)sqrt(variance) : 0.0f;
}

#endif // SENSORHUB_HAS_I2S
