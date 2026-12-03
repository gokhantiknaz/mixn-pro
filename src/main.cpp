#include <Arduino.h>
#include <lvgl.h>

#include "hal/buzzer.h"
#include "hal/display.h"
#include "hal/keypad.h"
#include "hal/power.h"
#include "net/net.h"
#include "services/settings.h"
#include "services/stir.h"
#include "services/test_store.h"
#include "services/time_service.h"
#include "ui/ui.h"

mixn::TestStore g_store;
mixn::Settings g_settings;
mixn::StirController g_stir;
mixn::TimeService g_time;

void setup() {
    Serial.begin(115200);
    delay(200);
    Serial.println("\n[MixN] boot");

    hal::displayInit();
    hal::keypadInit();  // seri klavye (Wokwi testi) - grup ui::init'ten once kurulmali
    hal::powerInit();
    hal::buzzerInit();

    g_settings.begin();
    hal::setBacklight(g_settings.brightness());
    g_store.begin();
    g_stir.begin();
    g_stir.setSpeed(g_settings.stirSpeed());  // son kullanilan hiz
    g_time.begin();
    net::wifiBegin();
    net::awBegin();

    ui::init(&g_store, &g_settings, &g_stir, &g_time);

    Serial.printf("[MixN] hazir - %u kayit, depo=%s, parlaklik=%u%%, saat=%s, rtc=%s\n",
                  static_cast<unsigned>(g_store.count()),
                  g_store.persistent() ? "kalici" : "RAM", g_settings.brightness(),
                  g_time.isSet() ? "ayarli" : "ayarli degil",
                  g_time.hasRtc() ? "BL8563" : "yok");

#ifdef MIXN_TOUR
    ui::startTour();
    Serial.println("[MixN] MIXN_TOUR aktif - otomatik ekran turu");
#endif
}

void loop() {
    uint32_t now = millis();
    g_stir.tick(now);
    g_time.tick(now);
    net::wifiTick(now);
    if (net::takeNtpSynced()) g_time.noteNtpSync();
    net::awTick(now);
    lv_timer_handler();
    ui::tick();
    delay(5);
}
