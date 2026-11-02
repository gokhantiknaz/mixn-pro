#pragma once
#include <stdint.h>
#include <time.h>

namespace mixn {

// Cihaz saati.
//   - PCF8563 RTC varsa (ONX2432G028 dahili BM8563): kesin kaynak. Acilista sistem saatine yuklenir,
//     periyodik yeniden senkron (ESP32 ic kaymasini duzeltir).
//   - RTC yoksa: kullanici elle ayarlar, epoch NVS'e yazilir (guc kesilince
//     yaklasik). Faz 2'de NTP.
class TimeService {
   public:
    void begin();
    void tick(uint32_t nowMs);  // ana loop'tan; RTC yeniden senkron

    time_t now() const { return time(nullptr); }
    bool isSet() const;
    bool hasRtc() const { return hasRtc_; }

    void setDateTime(int year, int mon, int day, int hour, int min);

    // ts<=0 -> false (out'a dokunmaz).
    // kind: 0="HH:MM"  1="dd.MM"  2="dd.MM.yyyy HH:MM"  3="dd.MM.yyyy"
    static bool format(time_t ts, char* out, int cap, int kind);

   private:
    void applyEpoch(time_t e, bool persist, bool toRtc);

    bool set_ = false;
    bool hasRtc_ = false;
    uint32_t lastSyncMs_ = 0;
};

}  // namespace mixn
