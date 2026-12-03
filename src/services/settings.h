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

    // Karistirici son kullanilan hiz - kapatip acinca sifirlanmasin diye.
    uint8_t stirSpeed() const { return stirSpeed_; }         // 0..100
    void setStirSpeed(uint8_t percent);

    // ---- dozaj (model/dosing) ----
    // Akvaryumdaki net su hacmi (L). 0 = girilmedi, dozaj hesabi yapilmaz.
    uint16_t tankLiters() const { return tankLiters_; }
    void setTankLiters(uint16_t liters);

    // Parametre hedefi (dahili birimde). Varsayilan: ideal araligin ortasi.
    float target(ParamType t) const;
    void setTarget(ParamType t, float value);

    // Secili katki: model/dosing kProducts indeksi, kProductNone veya kProductCustom.
    int doseProduct(ParamType t) const;
    void setDoseProduct(ParamType t, int index);

    // "Ozel" urun icin 100 L'de +1 birim ml degeri.
    float customMl(ParamType t) const;
    void setCustomMl(ParamType t, float mlPer100L);

    // Secili urunun ml/100 L/birim degeri; secim yoksa 0.
    float activeMlPer100L(ParamType t) const;

    // Arayuz dili indeksi (i18n::Lang: 0 tr, 1 en, 2 de). Hic secilmediyse
    // languageChosen() false -> ilk acilista dil secici gosterilir.
    bool languageChosen() const { return language_ != kLangUnset; }
    uint8_t language(uint8_t fallback) const {
        return languageChosen() ? language_ : fallback;
    }
    void setLanguage(uint8_t lang);

    // Ekran uykusu: dokunulmazsa kac dakika sonra arka isik kapanir; 0 = hic (Ultra U16).
    uint16_t sleepMinutes() const { return sleepMin_; }
    void setSleepMinutes(uint16_t minutes);  // en fazla kMaxSleepMin
    static constexpr uint16_t kMaxSleepMin = 24 * 60;
    // AquaWiz ekranlari aciksa uyuma (varsayilan acik).
    bool awKeepAwake() const { return awAwake_; }
    void setAwKeepAwake(bool on);

   private:
    void save();
    static constexpr uint8_t kLangUnset = 0xFF;
    static constexpr int kCount = static_cast<int>(ParamType::COUNT);
    uint8_t brightness_ = 80;
    uint8_t language_ = kLangUnset;
    uint8_t stirSpeed_ = 60;
    uint16_t tankLiters_ = 0;
    uint16_t sleepMin_ = 10;
    bool awAwake_ = true;
    float target_[kCount] = {};
    int8_t product_[kCount] = {-1, -1, -1, -1, -1};
    float customMl_[kCount] = {};
};

}  // namespace mixn
