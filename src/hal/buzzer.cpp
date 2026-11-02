#include "buzzer.h"

#include <Arduino.h>
#include <driver/i2s.h>
#include <lvgl.h>
#include <math.h>

#include "expander.h"

// Ayri buzzer yok: karttaki I2S hoparlor amfisinden (MX1.25 soket) bip.
// I2S (legacy driver, core 2.x ve 3.x'te var) surekli calisir, DMA bosken
// sifir basar. Amfi PCF8574 P0 ile sadece bip suresince acilir.
// I2C (PCF8574) erisimi yalnizca ana dongu thread'inden yapilir; ses ornekleri
// ayri bir FreeRTOS gorevinde uretilir (UI bloklanmaz).
namespace {

constexpr int kBclk = 14;
constexpr int kData = 15;
constexpr int kLrclk = 16;
constexpr i2s_port_t kPort = I2S_NUM_0;
constexpr uint32_t kRate = 16000;
constexpr int16_t kAmplitude = 4000;  // ~%12 - kucuk hoparlorde yeterli, cizirti yok
constexpr int kChunkFrames = 128;
constexpr uint32_t kAmpTailMs = 60;   // ton bittikten sonra amfi kapanma payi

struct Beep {
    uint16_t freqHz;
    uint16_t durationMs;
};

QueueHandle_t g_queue = nullptr;
lv_timer_t* g_ampOffTimer = nullptr;
bool g_ready = false;

void ampOffCb(lv_timer_t* t) {
    hal::expanderWrite(hal::exio::kI2sCtrl, false);
    lv_timer_pause(t);
}

void audioTask(void*) {
    int16_t buf[kChunkFrames * 2];  // stereo
    Beep b;
    for (;;) {
        if (xQueueReceive(g_queue, &b, portMAX_DELAY) != pdTRUE) continue;
        const uint32_t total = kRate * b.durationMs / 1000;
        const float step = 2.0f * static_cast<float>(M_PI) * b.freqHz / kRate;
        const uint32_t fade = kRate / 200;  // 5 ms giris/cikis rampasi - tik sesi olmasin
        float phase = 0.0f;
        for (uint32_t done = 0; done < total;) {
            const int n = static_cast<int>(min<uint32_t>(kChunkFrames, total - done));
            for (int i = 0; i < n; ++i) {
                const uint32_t k = done + i;
                float env = 1.0f;
                if (k < fade) env = static_cast<float>(k) / fade;
                else if (total - k < fade) env = static_cast<float>(total - k) / fade;
                const int16_t s = static_cast<int16_t>(kAmplitude * env * sinf(phase));
                buf[2 * i] = s;
                buf[2 * i + 1] = s;
                phase += step;
                if (phase > 2.0f * static_cast<float>(M_PI)) phase -= 2.0f * static_cast<float>(M_PI);
            }
            size_t written = 0;
            i2s_write(kPort, buf, n * 2 * sizeof(int16_t), &written, portMAX_DELAY);
            done += n;
        }
    }
}

}  // namespace

namespace hal {

void buzzerInit() {
    i2s_config_t cfg = {};
    cfg.mode = static_cast<i2s_mode_t>(I2S_MODE_MASTER | I2S_MODE_TX);
    cfg.sample_rate = kRate;
    cfg.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
    cfg.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
    cfg.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    cfg.dma_buf_count = 4;
    cfg.dma_buf_len = 256;
    cfg.tx_desc_auto_clear = true;  // veri yokken sessizlik bas

    i2s_pin_config_t pins = {};
    pins.mck_io_num = I2S_PIN_NO_CHANGE;
    pins.bck_io_num = kBclk;
    pins.ws_io_num = kLrclk;
    pins.data_out_num = kData;
    pins.data_in_num = I2S_PIN_NO_CHANGE;

    if (i2s_driver_install(kPort, &cfg, 0, nullptr) != ESP_OK ||
        i2s_set_pin(kPort, &pins) != ESP_OK) {
        Serial.println("[buzzer] I2S baslatilamadi - ses devre disi");
        return;
    }
    i2s_zero_dma_buffer(kPort);

    g_queue = xQueueCreate(4, sizeof(Beep));
    xTaskCreatePinnedToCore(audioTask, "beep", 3072, nullptr, 3, nullptr, 0);

    g_ampOffTimer = lv_timer_create(ampOffCb, 100, nullptr);
    lv_timer_pause(g_ampOffTimer);
    g_ready = (g_queue != nullptr);
}

void buzzerBeep(uint16_t freqHz, uint16_t durationMs) {
    if (!g_ready || freqHz == 0 || durationMs == 0) return;
    expanderWrite(exio::kI2sCtrl, true);
    Beep b{freqHz, durationMs};
    xQueueSend(g_queue, &b, 0);
    // Kuyruktaki onceki bipler de calsin diye kapanma suresi her bipte uzar.
    lv_timer_set_period(g_ampOffTimer, durationMs + kAmpTailMs);
    lv_timer_reset(g_ampOffTimer);
    lv_timer_resume(g_ampOffTimer);
}

}  // namespace hal
