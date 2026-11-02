#include "display.h"

#include <Arduino.h>
#include <Wire.h>
#include <Arduino_GFX_Library.h>
#include <Adafruit_CST8XX.h>

#include "expander.h"
#include "pwm.h"

// ONX3248G035 (3.5" ST7796 SPI + CST826) dahili baglanti haritasi. Kaynak:
//   github.com/OpenNextion/OpenNextion-SKU-ONX3248G035
//   Example Programs/ESP-Arduino/*/BoardConfig.h

namespace {

// Kartin tek I2C hatti: CST826 + PCF8574 + BL8563 RTC (bkz. rtc.cpp).
constexpr int kSdaPin = 8;
constexpr int kSclPin = 7;

constexpr int8_t kLcdSclk = 5;
constexpr int8_t kLcdMosi = 1;
constexpr int8_t kLcdMiso = -1;  // bagli degil
constexpr uint8_t kLcdDc = 3;
constexpr uint8_t kLcdCs = 2;
constexpr uint8_t kLcdBl = 6;

constexpr uint8_t kCst826Addr = 0x15;

// Dikey yerlesim (CLAUDE.md / decisions P6).
constexpr uint16_t kScreenW = 320;
constexpr uint16_t kScreenH = 480;
// Kismi render tamponu: 40 satir -> 320*40*2 = 25.6 KB (dahili SRAM).
constexpr uint32_t kBufPx = static_cast<uint32_t>(kScreenW) * 40;

constexpr uint8_t kBlChannel = 0;  // LEDC kanal 0/1 -> timer 0 (motor: 2)
constexpr uint32_t kBacklightFreq = 10000;
constexpr uint8_t kBacklightRes = 10;

lv_color_t g_drawBuf[kBufPx];

Arduino_DataBus* g_bus = nullptr;
Arduino_GFX* g_gfx = nullptr;
Adafruit_CST8XX g_touch;
bool g_touchReady = false;

// LCD reset GPIO degil, PCF8574 P6. Sira resmi 01_touch_test ile ayni.
void resetLcdViaExpander() {
    if (!hal::expanderInit()) {
        Serial.println("[disp] PCF8574 yok - LCD reset atlaniyor");
        return;
    }
    delay(20);
    hal::expanderWrite(hal::exio::kLcdRst, false);
    delay(120);
    hal::expanderWrite(hal::exio::kLcdRst, true);
    delay(120);
}

uint32_t tickCb() { return millis(); }

void flushCb(lv_display_t* disp, const lv_area_t* area, uint8_t* pxMap) {
    const uint32_t w = lv_area_get_width(area);
    const uint32_t h = lv_area_get_height(area);
    // LVGL 9 RGB565 native (little-endian) -> Arduino_GFX kendi byte sirasini halleder.
    g_gfx->draw16bitRGBBitmap(area->x1, area->y1, reinterpret_cast<uint16_t*>(pxMap), w, h);
    lv_display_flush_ready(disp);
}

void touchReadCb(lv_indev_t* /*indev*/, lv_indev_data_t* data) {
    static int16_t lastX = 0;
    static int16_t lastY = 0;
    if (g_touchReady && g_touch.touched()) {
        CST_TS_Point p = g_touch.getPoint();
        lastX = constrain(p.x, 0, static_cast<int16_t>(kScreenW - 1));
        lastY = constrain(p.y, 0, static_cast<int16_t>(kScreenH - 1));
        data->state = LV_INDEV_STATE_PRESSED;
    } else {
        data->state = LV_INDEV_STATE_RELEASED;
    }
    data->point.x = lastX;
    data->point.y = lastY;
}

}  // namespace

namespace hal {

void displayInit() {
    Wire.begin(kSdaPin, kSclPin, 400000);

    resetLcdViaExpander();

    // Vendor yonu: SWAP_XY=false, MIRROR_X=true, MIRROR_Y=false -> Arduino_GFX rotation 0.
    // Dokunmatik koordinatlari bu yonde LVGL ile hizali (vendor 08_battery_test).
    g_bus = new Arduino_HWSPI(kLcdDc, kLcdCs, kLcdSclk, kLcdMosi, kLcdMiso, &SPI, true);
    g_gfx = new Arduino_ST7796(g_bus, GFX_NOT_DEFINED, /*rotation=*/0, /*ips=*/false, kScreenW,
                               kScreenH);
    if (!g_gfx->begin(80000000)) {
        Serial.println("[disp] Arduino_GFX baslatilamadi");
    }
    g_gfx->fillScreen(BLACK);

    pwmAttach(kLcdBl, kBlChannel, kBacklightFreq, kBacklightRes);
    setBacklight(80);

    // Adafruit_CST8XX begin() icinde chip ID kontrolu yapiyor ve CST826'yi
    // reddedebiliyor (vendor notu). Cihaz I2C'de cevap veriyorsa yine de oku.
    g_touchReady = g_touch.begin(&Wire, kCst826Addr);
    if (!g_touchReady) {
        Wire.beginTransmission(kCst826Addr);
        g_touchReady = (Wire.endTransmission() == 0);
        Serial.printf("[disp] CST826 begin() basarisiz, I2C cevap=%s - %s\n",
                      g_touchReady ? "var" : "yok",
                      g_touchReady ? "okumaya devam" : "dokunmatik devre disi");
    }

    lv_init();
    lv_tick_set_cb(tickCb);

    lv_display_t* disp = lv_display_create(kScreenW, kScreenH);
    lv_display_set_flush_cb(disp, flushCb);
    lv_display_set_buffers(disp, g_drawBuf, nullptr, sizeof(g_drawBuf),
                           LV_DISPLAY_RENDER_MODE_PARTIAL);

    lv_indev_t* indev = lv_indev_create();
    lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(indev, touchReadCb);
}

void setBacklight(uint8_t percent) {
    if (percent > 100) percent = 100;
    pwmWrite(kLcdBl, kBlChannel,
             (static_cast<uint32_t>(percent) * ((1 << kBacklightRes) - 1)) / 100);
}

void recalibrateTouch() {
    Serial.println("[disp] CST826 kapasitif dokunmatik - kalibrasyon gerekmiyor");
}

}  // namespace hal
