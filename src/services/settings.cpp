#include "services/settings.h"

#include <Preferences.h>
#include <stdio.h>

namespace mixn {

namespace {
constexpr const char* kNs = "mixn";
}

void Settings::begin() {
    Preferences p;
    if (p.begin(kNs, /*readOnly=*/true)) {
        brightness_ = p.getUChar("bright", 80);
        language_ = p.getUChar("lang", kLangUnset);
        char key[8];
        for (int i = 0; i < static_cast<int>(ParamType::COUNT); ++i) {
            snprintf(key, sizeof(key), "dose%d", i);
            doseRatio_[i] = p.getFloat(key, 0.0f);
        }
        p.end();
    }
    if (brightness_ < 10) brightness_ = 10;
    if (brightness_ > 100) brightness_ = 100;
}

void Settings::save() {
    Preferences p;
    if (!p.begin(kNs, /*readOnly=*/false)) return;
    p.putUChar("bright", brightness_);
    p.end();
}

void Settings::setLanguage(uint8_t lang) {
    language_ = lang;
    Preferences p;
    if (!p.begin(kNs, /*readOnly=*/false)) return;
    p.putUChar("lang", language_);
    p.end();
}

void Settings::setBrightness(uint8_t percent) {
    if (percent < 10) percent = 10;
    if (percent > 100) percent = 100;
    brightness_ = percent;
    save();
}

float Settings::doseRatio(ParamType t) const {
    const int i = static_cast<int>(t);
    if (i < 0 || i >= static_cast<int>(ParamType::COUNT)) return 0.0f;
    return doseRatio_[i];
}

void Settings::setDoseRatio(ParamType t, float mlPerUnit) {
    const int i = static_cast<int>(t);
    if (i < 0 || i >= static_cast<int>(ParamType::COUNT)) return;
    if (mlPerUnit < 0.0f) mlPerUnit = 0.0f;
    if (mlPerUnit > 50.0f) mlPerUnit = 50.0f;
    doseRatio_[i] = mlPerUnit;

    Preferences p;
    if (!p.begin(kNs, /*readOnly=*/false)) return;
    char key[8];
    snprintf(key, sizeof(key), "dose%d", i);
    p.putFloat(key, mlPerUnit);
    p.end();
}

}  // namespace mixn
