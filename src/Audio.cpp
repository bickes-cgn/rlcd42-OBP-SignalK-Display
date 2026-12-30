#include "LogBuffer.h"
#include "Audio.h"
#include "Board.h"

#ifdef SIMULATOR
#include <vector>
namespace Audio {
std::vector<Played> played;
static bool on = false;
bool begin(int volume) { on = volume > 0; return on; }
bool available() { return on; }
void tone(uint32_t frequency, uint32_t durationMs) {
    if (on) played.push_back({frequency, durationMs});
}
}
#elif defined(HW_OBP40)

// passive buzzer of the OBP40, driven by LEDC; the volume sets the duty cycle (50 % = full)
namespace Audio {
static const int CHANNEL = 2;
static uint32_t duty = 0;
static QueueHandle_t queue = nullptr;
struct Request { uint32_t frequency, duration; };

static void task(void *) {
    Request r;
    while (true) {
        if (xQueueReceive(queue, &r, portMAX_DELAY) != pdTRUE) continue;
        ledcSetup(CHANNEL, r.frequency, 8);
        ledcWrite(CHANNEL, duty);
        vTaskDelay(pdMS_TO_TICKS(r.duration));
        ledcWrite(CHANNEL, 0);
    }
}

bool begin(int volume) {
    pinMode(BUZZER_PIN, OUTPUT);
    digitalWrite(BUZZER_PIN, LOW);
    if (volume <= 0) return false;
    duty = max(1, min(volume, 100) * 128 / 100);
    ledcSetup(CHANNEL, 2000, 8);
    ledcAttachPin(BUZZER_PIN, CHANNEL);
    ledcWrite(CHANNEL, 0);
    queue = xQueueCreate(6, sizeof(Request));
    xTaskCreate(task, "audio", 2048, nullptr, 2, nullptr);
    return true;
}

bool available() { return queue != nullptr; }

void tone(uint32_t frequency, uint32_t durationMs) {
    if (!queue || frequency == 0 || durationMs == 0) return;
    Request r = {frequency, min(durationMs, (uint32_t)5000)};
    xQueueSend(queue, &r, 0);
}
} // namespace Audio

#else

#include <Wire.h>
#include <driver/i2s.h>
#include <math.h>

// Register sequence after Espressif's esp_codec_dev ES8311 driver (Apache-2.0),
// as used in Waveshare's audio example for this board: slave mode, MCLK from
// the ESP32 at 256 x fs, 16 kHz, 16 bit I2S, DAC only.
namespace Audio {

static const int SAMPLE_RATE = 16000;
static const uint32_t AMP_STARTUP_MS = 150; // silence after switching the amplifier on (80 ms: some key tones were lost)
static const uint32_t AMP_HOLD_MS = 30000; // amplifier stays on after the last tone: no new start while keys are used
static const i2s_port_t PORT = I2S_NUM_0;
static bool ready = false;
static QueueHandle_t queue = nullptr;
struct Request { uint32_t frequency, duration; };

static bool wr(uint8_t reg, uint8_t value) {
    Wire.beginTransmission(ES8311_ADDR);
    Wire.write(reg);
    Wire.write(value);
    return Wire.endTransmission() == 0;
}

static uint8_t rd(uint8_t reg) {
    Wire.beginTransmission(ES8311_ADDR);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) return 0;
    if (Wire.requestFrom((uint8_t)ES8311_ADDR, (uint8_t)1) != 1) return 0;
    return Wire.read();
}

static bool codecInit(int volume) {
    // open
    wr(0x44, 0x08);                     // I2C noise immunity, written twice (first write may fail)
    if (!wr(0x44, 0x08)) return false;
    wr(0x01, 0x30);
    wr(0x02, 0x00);
    wr(0x03, 0x10);
    wr(0x16, 0x24);
    wr(0x04, 0x10);
    wr(0x05, 0x00);
    wr(0x0B, 0x00);
    wr(0x0C, 0x00);
    wr(0x10, 0x1F);
    wr(0x11, 0x7F);
    wr(0x00, 0x80);                     // slave mode
    wr(0x01, 0x3F);                     // clocks on, MCLK from pin, not inverted
    wr(0x06, rd(0x06) & ~0x20);         // SCLK not inverted
    wr(0x13, 0x10);
    wr(0x1B, 0x0A);
    wr(0x1C, 0x6A);
    wr(0x44, 0x58);
    // I2S format, 16 bit
    wr(0x09, (rd(0x09) & 0xFC) | 0x0C);
    wr(0x0A, (rd(0x0A) & 0xFC) | 0x0C);
    // clock coefficients for MCLK 4.096 MHz / 16 kHz: pre_div 1, mult 1, dividers 1,
    // fs_mode 0, lrck 0x00FF, bclk_div 4, adc_osr 0x10, dac_osr 0x20
    wr(0x02, rd(0x02) & 0x07);
    wr(0x05, 0x00);
    wr(0x03, (rd(0x03) & 0x80) | 0x10);
    wr(0x04, (rd(0x04) & 0x80) | 0x20);
    wr(0x07, rd(0x07) & 0xC0);
    wr(0x08, 0xFF);
    wr(0x06, (rd(0x06) & 0xE0) | (4 - 1));
    // start, DAC only
    wr(0x00, 0x80);
    wr(0x01, 0x3F);
    wr(0x09, rd(0x09) & 0xBF);          // DAC input on
    wr(0x0A, rd(0x0A) | 0x40);          // ADC output off
    wr(0x17, 0xBF);
    wr(0x0E, 0x02);
    wr(0x12, 0x00);
    wr(0x14, 0x1A);
    wr(0x14, rd(0x14) & ~0x40);         // no digital microphone
    wr(0x0D, 0x01);
    wr(0x15, 0x40);
    wr(0x37, 0x08);
    wr(0x45, 0x00);
    // volume: 0.5 dB per step, 0xBF = 0 dB; 1..100 % spans -49.5 .. 0 dB
    int reg = 0xBF - (100 - volume);
    wr(0x32, (uint8_t)constrain(reg, 0, 0xBF));
    wr(0x31, rd(0x31) & 0x9F);          // unmute
    return true;
}

static bool i2sInit() {
    i2s_config_t cfg = {};
    cfg.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX);
    cfg.sample_rate = SAMPLE_RATE;
    cfg.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
    cfg.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
    cfg.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    cfg.dma_buf_count = 4;
    cfg.dma_buf_len = 256;
    cfg.use_apll = false;
    cfg.tx_desc_auto_clear = true;      // silence when nothing is written
    cfg.mclk_multiple = I2S_MCLK_MULTIPLE_256;
    if (i2s_driver_install(PORT, &cfg, 0, nullptr) != ESP_OK) return false;
    i2s_pin_config_t pins = {};
    pins.mck_io_num = I2S_MCLK_PIN;
    pins.bck_io_num = I2S_BCLK_PIN;
    pins.ws_io_num = I2S_WS_PIN;
    pins.data_out_num = I2S_DOUT_PIN;
    pins.data_in_num = I2S_PIN_NO_CHANGE;
    if (i2s_set_pin(PORT, &pins) != ESP_OK) return false;
    i2s_zero_dma_buffer(PORT);
    return true;
}

static void writeSilence(uint32_t ms) {
    static int16_t zero[128] = {0};
    uint32_t frames = SAMPLE_RATE * ms / 1000;
    while (frames > 0) {
        uint32_t n = frames > 64 ? 64 : frames; // 64 stereo frames = 128 samples
        size_t written;
        i2s_write(PORT, zero, n * 4, &written, portMAX_DELAY);
        frames -= n;
    }
}

static void play(const Request &r) {
    const uint32_t total = SAMPLE_RATE * r.duration / 1000;
    const uint32_t fade = SAMPLE_RATE * 8 / 1000; // 8 ms ramps: no clicks, softer sound
    const float step = 2.0f * PI * r.frequency / SAMPLE_RATE;
    int16_t buf[128];
    float phase = 0;
    uint32_t i = 0;
    while (i < total) {
        int n = 0;
        while (n < 128 && i < total) {
            float gain = 1.0f;
            if (i < fade) gain = (float)i / fade;
            else if (total - i < fade) gain = (float)(total - i) / fade;
            int16_t v = (int16_t)(sinf(phase) * 16000.0f * gain);
            buf[n++] = v;   // left
            buf[n++] = v;   // right
            phase += step;
            if (phase > 2.0f * PI) phase -= 2.0f * PI;
            i++;
        }
        size_t written;
        i2s_write(PORT, buf, n * sizeof(int16_t), &written, portMAX_DELAY);
    }
}

static void task(void *) {
    Request r;
    while (true) {
        if (xQueueReceive(queue, &r, portMAX_DELAY) != pdTRUE) continue;
        digitalWrite(AMP_ENABLE_PIN, HIGH);
        // the amplifier needs some time after switching on; with 10 ms short key tones
        // (15 ms) were not heard at all, only the long alarm tones
        writeSilence(AMP_STARTUP_MS);
        play(r);
        // the amplifier stays on for a few seconds, so the next key tone sounds at once
        while (xQueueReceive(queue, &r, pdMS_TO_TICKS(AMP_HOLD_MS)) == pdTRUE) {
            writeSilence(20);
            play(r);
        }
        writeSilence(40);                // let the DMA run empty
        digitalWrite(AMP_ENABLE_PIN, LOW);
    }
}

bool begin(int volume) {
    pinMode(AMP_ENABLE_PIN, OUTPUT);
    digitalWrite(AMP_ENABLE_PIN, LOW);
    if (volume <= 0) return false;
    if (volume > 100) volume = 100;
    if (!i2sInit()) {                    // MCLK must run before the codec is set up
        logBook.println("audio: I2S not available");
        return false;
    }
    if (!codecInit(volume)) {
        logBook.println("audio: ES8311 does not answer");
        return false;
    }
    queue = xQueueCreate(6, sizeof(Request));
    xTaskCreate(task, "audio", 3072, nullptr, 2, nullptr);
    ready = true;
    return true;
}

bool available() { return ready; }

void tone(uint32_t frequency, uint32_t durationMs) {
    if (!ready || frequency == 0 || durationMs == 0) return;
    if (durationMs > 5000) durationMs = 5000;
    Request r = {frequency, durationMs};
    xQueueSend(queue, &r, 0);
}

} // namespace Audio
#endif
