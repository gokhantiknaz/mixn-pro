#pragma once
#include <stdint.h>

#include "model/parameter.h"

namespace mixn {

// Kalici kullanici ayarlari (NVS / Preferences). Setter'lar aninda yazar.
class Settings {
   public:
    void begin();

    uint8_t brightness() const { return brightness_; }      // 10..100
    void setBrightness(uint8_t percent);

    // Basit dozaj onerisi kalibrasyonu: 1 birim (ppm/dKH) yukseltmek icin
    // gereken katki miktari (ml). 0 = ayarlanmadi, oneri gosterilmez.
    float doseRatio(ParamType t) const;
    void setDoseRatio(ParamType t, float mlPerUnit);

    // Arayuz dili indeksi (i18n::Lang: 0 tr, 1 en, 2 de). Hic secilmediyse
    // languageChosen() false -> ilk acilista dil secici gosterilir.
    bool languageChosen() const { return language_ != kLangUnset; }
    uint8_t language(uint8_t fallback) const {
        return languageChosen() ? language_ : fallback;
    }
    void setLanguage(uint8_t lang);

   private:
    void save();
    static constexpr uint8_t kLangUnset = 0xFF;
    uint8_t brightness_ = 80;
    uint8_t language_ = kLangUnset;
    float doseRatio_[static_cast<int>(ParamType::COUNT)] = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
};

}  // namespace mixn
