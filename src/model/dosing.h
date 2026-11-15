#pragma once
#include <stdint.h>

#include "model/parameter.h"

// Katki urunu tabanli dozaj hesabi. Arduino'ya bagimsiz - native ortamda test edilir.

namespace mixn {

// Hazir katki urunu. mlPer100L = 100 L suda parametreyi 1 birim
// (KH: 1 dKH, Ca/Mg: 1 ppm) yukseltmek icin gereken ml.
struct Product {
    ParamType param;
    const char* brand;
    const char* name;
    float mlPer100L;
};

// Settings'te saklanan urun secimi icin ozel degerler.
constexpr int kProductNone = -1;    // secilmedi
constexpr int kProductCustom = -2;  // "Ozel" - ml degeri kullanici girer

int productCount();
// Gecersiz indeks icin nullptr.
const Product* product(int index);

// Dozla yukseltilebilen parametreler: KH, Ca, Mg.
bool isDosable(ParamType t);

// Hedefe ulasmak icin gereken toplam ml.
// current >= target, mlPer100L <= 0 veya tankL == 0 ise 0.
float doseMl(float current, float target, float mlPer100L, uint16_t tankL);

}  // namespace mixn
