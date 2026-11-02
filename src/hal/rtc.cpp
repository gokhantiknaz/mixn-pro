#include "rtc.h"

#include <RTClib.h>
#include <Wire.h>

namespace {
// Ekran/dokunmatik ile paylasimli bus (bkz. display.cpp) - RTC_PCF8563::begin
// Wire'i tekrar Wire.begin ile baslatmiyor, sadece varolan bus'ta cihazi arar.
constexpr int kSda = 8;
constexpr int kScl = 7;

RTC_PCF8563 g_rtc;
bool g_present = false;
}  // namespace

namespace hal {

bool rtcInit() {
    Wire.begin(kSda, kScl);
    g_present = g_rtc.begin(&Wire);
    return g_present;
}

bool rtcPresent() { return g_present; }

time_t rtcNow() {
    if (!g_present) return 0;
    DateTime dt = g_rtc.now();
    if (!dt.isValid() || dt.year() < 2025) return 0;
    return static_cast<time_t>(dt.unixtime());
}

void rtcSet(time_t epoch) {
    if (!g_present) return;
    g_rtc.adjust(DateTime(static_cast<uint32_t>(epoch)));
}

bool rtcLostPower() { return g_present && g_rtc.lostPower(); }

}  // namespace hal
