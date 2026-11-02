#pragma once
#include <time.h>

// Dahili BL8563 RTC (ONX3248G035 karti uzerinde lehimli, I2C: SDA=GPIO8,
// SCL=GPIO7 - ekran/dokunmatik ile ayni bus). BL8563 register seviyesinde NXP
// PCF8563 ile uyumlu, RTClib'in RTC_PCF8563 sinifiyla suruluyor. Modul yoksa
// hepsi sessizce basarisiz (src/hal/rtc.cpp, klasik ESP32+DS3231 hedefiyle ayni davranis).
namespace hal {

bool rtcInit();               // Wire + PCF8563; modul cevap verdi mi
bool rtcPresent();

time_t rtcNow();              // RTC'den epoch (yok/gecersizse 0)
void rtcSet(time_t epoch);    // RTC'ye yaz
bool rtcLostPower();          // pil/coin cell dustu mu (guc kaybi sonrasi true)

}  // namespace hal
