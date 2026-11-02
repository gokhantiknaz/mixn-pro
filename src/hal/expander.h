#pragma once
#include <stdint.h>

// Kart uzerindeki PCF8574 IO genisletici (I2C 0x38). LCD reset, SD CS, amfi
// acma, sarj durumu gibi hatlar buradan geciyor. PCF8574 byte bazli yazildigi
// icin tum moduller bu ortak, onbellekli durum uzerinden yazar - bir modulun
// yazisi digerinin bitini bozmaz.
namespace hal {

namespace exio {
constexpr uint8_t kI2sCtrl = 0;  // hoparlor amfisi: HIGH = acik
constexpr uint8_t kRtcInt = 1;
constexpr uint8_t kChgN = 2;     // sarj entegresi durum hatti (giris)
constexpr uint8_t kCamPwdn = 3;
constexpr uint8_t kLcdRst = 6;   // LOW = reset
constexpr uint8_t kSdCs = 7;
}  // namespace exio

// Wire.begin() sonrasi cagrilir. Baslangic durumu: amfi KAPALI (acilis
// "pat" sesini onlemek icin), diger tum bitler HIGH (girisler serbest).
bool expanderInit();
bool expanderReady();

void expanderWrite(uint8_t bit, bool level);
bool expanderRead(uint8_t bit);  // yazilmis HIGH bitler giris olarak okunabilir

}  // namespace hal
