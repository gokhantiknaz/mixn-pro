#include "power.h"

#include <Arduino.h>

#include "expander.h"

namespace {
// Kartin pil ADC hatti, vendor 08_battery_test: BATTERY_ADC_PIN = 4,
// ust 1.05 MOhm / alt 2.15 MOhm -> Vbat = Vadc * 3.20 / 2.15.
// Fabrika ADC kalibrasyonu olabilir de olmayabilir de - gercek kartta
// multimetreyle karsilastirilip gerekirse ince ayar yapilacak.
constexpr int kPin = 4;
constexpr float kDivider = (1.05f + 2.15f) / 2.15f;  // ~1.488
constexpr int kSamples = 8;

// 1S LiPo: (mV, %) - azalan sirali, lineer interpolasyon
const int kCurve[][2] = {
    {4200, 100}, {4000, 85}, {3850, 60}, {3750, 40},
    {3650, 20},  {3500, 8},  {3300, 0},
};

uint16_t rawMv() {
    uint32_t acc = 0;
    for (int i = 0; i < kSamples; ++i) acc += analogReadMilliVolts(kPin);
    return static_cast<uint16_t>(acc / kSamples);
}
}  // namespace

namespace hal {

void powerInit() { analogSetPinAttenuation(kPin, ADC_11db); }

uint16_t batteryMillivolts() {
    return static_cast<uint16_t>(rawMv() * kDivider);
}

bool batteryValid() {
    uint16_t mv = batteryMillivolts();
    return mv > 2500 && mv < 5000;
}

uint8_t batteryPercent() {
    int mv = batteryMillivolts();
    if (mv >= kCurve[0][0]) return 100;
    const int n = sizeof(kCurve) / sizeof(kCurve[0]);
    if (mv <= kCurve[n - 1][0]) return 0;
    for (int i = 0; i < n - 1; ++i) {
        int m0 = kCurve[i][0], p0 = kCurve[i][1];
        int m1 = kCurve[i + 1][0], p1 = kCurve[i + 1][1];
        if (mv <= m0 && mv > m1) {
            return static_cast<uint8_t>(p1 + (long)(mv - m1) * (p0 - p1) / (m0 - m1));
        }
    }
    return 0;
}

bool batteryLow() { return batteryValid() && batteryPercent() < 15; }

// Vendor 08_battery_test HIGH okumayi "Charging" olarak gosteriyor (isim CHG_N
// olsa da). TODO(donanim): USB takili/cekili iken gercek kartta dogrula.
bool batteryCharging() { return expanderRead(exio::kChgN); }

}  // namespace hal
