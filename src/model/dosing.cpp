#include "model/dosing.h"

namespace mixn {

namespace {

// Kaynak: urun etiketleri (kullanici tablosu, 29.09.2026; ../mixn v1). Deger = 100 L'de +1 birim icin ml.
const Product kProducts[] = {
    {ParamType::KH, "Aquaforest",   "KH Plus New",          20.00f},
    {ParamType::KH, "Fauna Marin",  "Balling Light KH",     20.00f},
    {ParamType::KH, "Fauna Marin",  "Elementals KH",        20.00f},
    {ParamType::KH, "Red Sea",      "Foundation B",         29.41f},
    {ParamType::KH, "Tropic Marin", "Component KH",         35.71f},

    {ParamType::CA, "Aquaforest",   "Ca Plus New",          0.50f},
    {ParamType::CA, "Red Sea",      "Foundation A",         0.50f},
    {ParamType::CA, "Fauna Marin",  "Balling Light Ca",     0.91f},
    {ParamType::CA, "Tropic Marin", "Original Balling Ca",  2.33f},
    {ParamType::CA, "Tropic Marin", "Component Ca",         5.00f},

    {ParamType::MG, "Aquaforest",   "Mg Plus New",          1.00f},
    {ParamType::MG, "Fauna Marin",  "Elementals Mg",        1.00f},
    {ParamType::MG, "Red Sea",      "Foundation C",         1.00f},
    {ParamType::MG, "Tropic Marin", "Component Mg",         1.00f},
    {ParamType::MG, "Fauna Marin",  "Balling Light Mg",     2.00f},
};

constexpr int kProductCount = static_cast<int>(sizeof(kProducts) / sizeof(kProducts[0]));

}  // namespace

int productCount() { return kProductCount; }

const Product* product(int index) {
    if (index < 0 || index >= kProductCount) return nullptr;
    return &kProducts[index];
}

bool isDosable(ParamType t) {
    return t == ParamType::KH || t == ParamType::CA || t == ParamType::MG;
}

float doseMl(float current, float target, float mlPer100L, uint16_t tankL) {
    if (current >= target || mlPer100L <= 0.0f || tankL == 0) return 0.0f;
    return (target - current) * mlPer100L * (static_cast<float>(tankL) / 100.0f);
}

}  // namespace mixn
