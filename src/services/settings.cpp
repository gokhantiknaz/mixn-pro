#include "services/settings.h"

#include <Preferences.h>
#include <stdio.h>

#include "model/dosing.h"

namespace mixn {

namespace {
constexpr const char* kNs = "mixn";

constexpr int kCount = static_cast<int>(ParamType::COUNT);

bool validIndex(ParamType t) {
    const int i = static_cast<int>(t);
    return i >= 0 && i < kCount;
}

float idealMid(ParamType t) {
    const ParamInfo& p = paramInfo(t);
    return (p.idealLow + p.idealHigh) / 2.0f;
}

// Tek anahtara aninda yazar (setter'lar icin).
void putFloatKey(const char* fmt, int i, float v) {
    Preferences p;
    if (!p.begin(kNs, /*readOnly=*/false)) return;
    char key[8];
    snprintf(key, sizeof(key), fmt, i);
    p.putFloat(key, v);
    p.end();
}
}  // namespace

void Settings::begin() {
    for (int i = 0; i < kCount; ++i) {
        target_[i] = idealMid(static_cast<ParamType>(i));
        product_[i] = kProductNone;
        customMl_[i] = 0.0f;
    }

    Preferences p;
    if (p.begin(kNs, /*readOnly=*/true)) {
        brightness_ = p.getUChar("bright", 80);
        language_ = p.getUChar("lang", kLangUnset);
        stirSpeed_ = p.getUChar("stirspd", 60);
        sleepMin_ = p.getUShort("sleepmin", 10);
        awAwake_ = p.getUChar("awawake", 1) != 0;
        tankLiters_ = p.getUShort("tank", 0);
        char key[8];
        for (int i = 0; i < kCount; ++i) {
            snprintf(key, sizeof(key), "tgt%d", i);
            // getFloat eksik anahtarda hata logu basar; once isKey
            if (p.isKey(key)) target_[i] = p.getFloat(key, target_[i]);
            snprintf(key, sizeof(key), "prd%d", i);
            product_[i] = p.getChar(key, kProductNone);
            snprintf(key, sizeof(key), "cml%d", i);
            if (p.isKey(key)) customMl_[i] = p.getFloat(key, 0.0f);
        }
        p.end();
    }
    if (brightness_ < 10) brightness_ = 10;
    if (brightness_ > 100) brightness_ = 100;
    if (stirSpeed_ > 100) stirSpeed_ = 100;
    if (sleepMin_ > kMaxSleepMin) sleepMin_ = 10;
    for (int i = 0; i < kCount; ++i) {
        // tablo kucultulduyse ya da urun baska parametreye aitse secimi dusur
        if (product_[i] >= 0) {
            const Product* pr = product(product_[i]);
            if (!pr || pr->param != static_cast<ParamType>(i)) product_[i] = kProductNone;
        } else if (product_[i] != kProductCustom) {
            product_[i] = kProductNone;
        }
    }

    // Eski "ml/birim" kalibrasyonu (dose0..4, nextion-s3 kopyasindan) yerini urun tabanli
    // dozaja birakti - temizle.
    if (p.begin(kNs, /*readOnly=*/false)) {
        if (p.isKey("dose0")) {
            char key[8];
            for (int i = 0; i < kCount; ++i) {
                snprintf(key, sizeof(key), "dose%d", i);
                p.remove(key);
            }
        }
        p.end();
    }
}

void Settings::save() {
    Preferences p;
    if (!p.begin(kNs, /*readOnly=*/false)) return;
    p.putUChar("bright", brightness_);
    p.end();
}

void Settings::setBrightness(uint8_t percent) {
    if (percent < 10) percent = 10;
    if (percent > 100) percent = 100;
    brightness_ = percent;
    save();
}

void Settings::setStirSpeed(uint8_t percent) {
    if (percent > 100) percent = 100;
    if (percent == stirSpeed_) return;
    stirSpeed_ = percent;
    Preferences p;
    if (!p.begin(kNs, /*readOnly=*/false)) return;
    p.putUChar("stirspd", stirSpeed_);
    p.end();
}

void Settings::setLanguage(uint8_t lang) {
    language_ = lang;
    Preferences p;
    if (!p.begin(kNs, /*readOnly=*/false)) return;
    p.putUChar("lang", language_);
    p.end();
}

void Settings::setSleepMinutes(uint16_t minutes) {
    if (minutes > kMaxSleepMin) minutes = kMaxSleepMin;
    if (minutes == sleepMin_) return;
    sleepMin_ = minutes;
    Preferences p;
    if (!p.begin(kNs, /*readOnly=*/false)) return;
    p.putUShort("sleepmin", sleepMin_);
    p.end();
}

void Settings::setAwKeepAwake(bool on) {
    if (on == awAwake_) return;
    awAwake_ = on;
    Preferences p;
    if (!p.begin(kNs, /*readOnly=*/false)) return;
    p.putUChar("awawake", awAwake_ ? 1 : 0);
    p.end();
}

void Settings::setTankLiters(uint16_t liters) {
    if (liters > 5000) liters = 5000;
    tankLiters_ = liters;
    Preferences p;
    if (!p.begin(kNs, /*readOnly=*/false)) return;
    p.putUShort("tank", tankLiters_);
    p.end();
}

float Settings::target(ParamType t) const {
    return validIndex(t) ? target_[static_cast<int>(t)] : 0.0f;
}

void Settings::setTarget(ParamType t, float value) {
    if (!validIndex(t)) return;
    const ParamInfo& p = paramInfo(t);
    if (value < p.minValue) value = p.minValue;
    if (value > p.maxValue) value = p.maxValue;
    const int i = static_cast<int>(t);
    target_[i] = value;
    putFloatKey("tgt%d", i, value);
}

int Settings::doseProduct(ParamType t) const {
    return validIndex(t) ? product_[static_cast<int>(t)] : kProductNone;
}

void Settings::setDoseProduct(ParamType t, int index) {
    if (!validIndex(t)) return;
    if (index >= 0) {
        const Product* pr = product(index);
        if (!pr || pr->param != t) return;
    } else if (index != kProductCustom) {
        index = kProductNone;
    }
    const int i = static_cast<int>(t);
    product_[i] = static_cast<int8_t>(index);

    Preferences p;
    if (!p.begin(kNs, /*readOnly=*/false)) return;
    char key[8];
    snprintf(key, sizeof(key), "prd%d", i);
    p.putChar(key, product_[i]);
    p.end();
}

float Settings::customMl(ParamType t) const {
    return validIndex(t) ? customMl_[static_cast<int>(t)] : 0.0f;
}

void Settings::setCustomMl(ParamType t, float mlPer100L) {
    if (!validIndex(t)) return;
    if (mlPer100L < 0.0f) mlPer100L = 0.0f;
    if (mlPer100L > 1000.0f) mlPer100L = 1000.0f;
    const int i = static_cast<int>(t);
    customMl_[i] = mlPer100L;
    putFloatKey("cml%d", i, mlPer100L);
}

float Settings::activeMlPer100L(ParamType t) const {
    const int sel = doseProduct(t);
    if (sel == kProductCustom) return customMl(t);
    const Product* pr = product(sel);
    return pr ? pr->mlPer100L : 0.0f;
}

}  // namespace mixn
