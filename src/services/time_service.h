#pragma once
#include <stdint.h>
#include <time.h>

namespace mixn {

// Cihaz saati.
//   - BL8563 RTC (kart uzerinde, PCF8563 uyumlu): kesin kaynak. Acilista sistem saatine yuklenir,
//     periyodik yeniden senkron (ESP32 ic kaymasini duzeltir).
//   - RTC yoksa: kullanici elle ayarlar, epoch NVS'e yazilir (guc kesilince
//     yaklasik).
//   - WiFi varsa NTP (net/wifi.cpp) sistem saatini ayarlar -> noteNtpSync().
class TimeService {
   public:
    void begin();
    void tick(uint32_t nowMs);  // ana loop'tan; RTC yeniden senkron

    time_t now() const { return time(nullptr); }
    bool isSet() const;
    bool hasRtc() const { return hasRtc_; }

    void setDateTime(int year, int mon, int day, int hour, int min);

    // NTP sistem saatini ayarladi (net::takeNtpSynced): NVS'e ve RTC'ye yaz.
    void noteNtpSync();
    bool ntpSynced() const { return ntp_; }

    // ts<=0 -> false (out'a dokunmaz).
    // kind: 0="HH:MM"  1="dd.MM"  2="dd.MM.yyyy HH:MM"  3="dd.MM.yyyy"
    static bool format(time_t ts, char* out, int cap, int kind);

   private:
    void applyEpoch(time_t e, bool persist, bool toRtc);

    bool set_ = false;
    bool hasRtc_ = false;
    bool ntp_ = false;
    uint32_t lastSyncMs_ = 0;
};

}  // namespace mixn
