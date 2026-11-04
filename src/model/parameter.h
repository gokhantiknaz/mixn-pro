#pragma once
#include <stdint.h>

// Akvaryum test parametreleri ve referans araliklari.
// Arduino'ya bagimsiz - native ortamda test edilebilir.

namespace mixn {

enum class ParamType : uint8_t { KH = 0, CA, MG, NO3, PO4, COUNT };

enum class Unit : uint8_t { PPM = 0, DKH };

// Not: LOW/HIGH Arduino makrolari oldugu icin PascalCase kullaniyoruz.
enum class Status : uint8_t { Low = 0, Ideal, High };

struct ParamInfo {
    ParamType type;
    const char* code;    // "KH" - dilden bagimsiz; uzun ad: i18n::paramName()
    Unit unit;           // dahili saklama birimi
    float idealLow;
    float idealHigh;
    float step;          // -/+ artis miktari
    float minValue;
    float maxValue;
    float defaultValue;  // giris ekraninda baslangic
    uint8_t decimals;    // gosterim hassasiyeti
};

// Gecersiz tip icin KH bilgisini dondurur (asla nullptr degil).
const ParamInfo& paramInfo(ParamType t);

Status paramStatus(ParamType t, float value);

const char* unitLabel(Unit u);  // "dKH" / "ppm" - her dilde ayni
// Durum metni dile bagli: i18n::statusName().

// value'yu decimals hassasiyetiyle metne yazar (ondalik ayirici hep '.';
// gosterimde i18n::localizeNumber). Dondurulen: yazilan karakter sayisi.
int formatValue(ParamType t, float value, char* out, int cap);

}  // namespace mixn
