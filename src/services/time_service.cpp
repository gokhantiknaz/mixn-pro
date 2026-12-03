#include "services/time_service.h"

#include <Arduino.h>
#include <Preferences.h>
#include <sys/time.h>

#include "hal/rtc.h"

namespace mixn {

namespace {
constexpr const char* kNs = "mixn_time";
constexpr time_t kMinValid = 1735689600;      // 2025-01-01 00:00 UTC
constexpr uint32_t kResyncMs = 30UL * 60000;  // 30 dk
}  // namespace

void TimeService::applyEpoch(time_t e, bool persist, bool toRtc) {
    if (e < kMinValid) return;

    struct timeval tv;
    tv.tv_sec = e;
    tv.tv_usec = 0;
    settimeofday(&tv, nullptr);
    set_ = true;

    if (persist) {
        Preferences p;
        if (p.begin(kNs, /*readOnly=*/false)) {
            p.putULong("epoch", static_cast<uint32_t>(e));
            p.end();
        }
    }
    if (toRtc && hasRtc_) hal::rtcSet(e);
}

void TimeService::begin() {
    hasRtc_ = hal::rtcInit();

    if (hasRtc_ && !hal::rtcLostPower()) {
        time_t e = hal::rtcNow();
        if (e > kMinValid) {
            applyEpoch(e, /*persist=*/true, /*toRtc=*/false);
            Serial.println("[time] RTC'den yuklendi");
            return;
        }
    }
    if (hasRtc_) Serial.println("[time] RTC var ama zaman gecersiz (pil?)");

    // RTC yok / gecersiz -> NVS
    Preferences p;
    if (p.begin(kNs, /*readOnly=*/true)) {
        uint32_t e = p.getULong("epoch", 0);
        p.end();
        if (static_cast<time_t>(e) > kMinValid) {
            applyEpoch(static_cast<time_t>(e), /*persist=*/false,
                       /*toRtc=*/true);  // RTC varsa yakla
        }
    }
}

void TimeService::tick(uint32_t nowMs) {
    if (!hasRtc_) return;
    if (nowMs - lastSyncMs_ < kResyncMs) return;
    lastSyncMs_ = nowMs;

    time_t e = hal::rtcNow();
    if (e > kMinValid) applyEpoch(e, /*persist=*/false, /*toRtc=*/false);
}

void TimeService::noteNtpSync() {
    ntp_ = true;
    applyEpoch(time(nullptr), /*persist=*/true, /*toRtc=*/true);
    Serial.println("[time] NTP ile ayarlandi");
}

bool TimeService::isSet() const { return set_ || time(nullptr) > kMinValid; }

void TimeService::setDateTime(int year, int mon, int day, int hour, int min) {
    struct tm t = {};
    t.tm_year = year - 1900;
    t.tm_mon = mon - 1;
    t.tm_mday = day;
    t.tm_hour = hour;
    t.tm_min = min;
    t.tm_sec = 0;
    t.tm_isdst = 0;

    applyEpoch(mktime(&t), /*persist=*/true, /*toRtc=*/true);
}

bool TimeService::format(time_t ts, char* out, int cap, int kind) {
    if (ts <= 0 || !out || cap <= 0) return false;
    struct tm t;
    localtime_r(&ts, &t);
    const char* fmt = (kind == 0)   ? "%H:%M"
                      : (kind == 1) ? "%d.%m"
                      : (kind == 3) ? "%d.%m.%Y"
                                    : "%d.%m.%Y %H:%M";
    return strftime(out, cap, fmt, &t) > 0;
}

}  // namespace mixn
