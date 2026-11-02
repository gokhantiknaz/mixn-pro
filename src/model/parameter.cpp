#include "model/parameter.h"

#include <math.h>
#include <stdio.h>

namespace mixn {

namespace {

// KH dKH, digerleri ppm. Sira ParamType ile ayni.
const ParamInfo kInfo[] = {
    // type            code   name                  unit          iLow    iHigh   step    min     max      def      dec
    {ParamType::KH,   "KH",  "Karbonat Sertligi",  Unit::DKH,      7.0f,   11.0f,  0.1f,   0.0f,   20.0f,    8.0f,   1},
    {ParamType::CA,   "Ca",  "Kalsiyum",           Unit::PPM,    380.0f,  450.0f,  5.0f,   0.0f,  600.0f,  420.0f,   0},
    {ParamType::MG,   "Mg",  "Magnezyum",          Unit::PPM,   1250.0f, 1400.0f, 10.0f,   0.0f, 2000.0f, 1350.0f,   0},
    {ParamType::NO3,  "NO3", "Nitrat",             Unit::PPM,      1.0f,   10.0f,  0.5f,   0.0f,  100.0f,    5.0f,    1},
    {ParamType::PO4,  "PO4", "Fosfat",             Unit::PPM,     0.03f,   0.10f,  0.01f,  0.0f,    2.0f,   0.05f,   2},
};

static_assert(sizeof(kInfo) / sizeof(kInfo[0]) == static_cast<int>(ParamType::COUNT),
              "kInfo tablosu ParamType ile eslesmiyor");

}  // namespace

const ParamInfo& paramInfo(ParamType t) {
    const int i = static_cast<int>(t);
    if (i < 0 || i >= static_cast<int>(ParamType::COUNT)) return kInfo[0];
    return kInfo[i];
}

Status paramStatus(ParamType t, float value) {
    const ParamInfo& p = paramInfo(t);
    if (value < p.idealLow) return Status::Low;
    if (value > p.idealHigh) return Status::High;
    return Status::Ideal;
}

const char* unitLabel(Unit u) { return (u == Unit::DKH) ? "dKH" : "ppm"; }

const char* statusLabel(Status s) {
    switch (s) {
        case Status::Low:   return "Dusuk";
        case Status::Ideal: return "Ideal";
        case Status::High:  return "Yuksek";
    }
    return "-";
}

int formatValue(ParamType t, float value, char* out, int cap) {
    if (!out || cap <= 0) return 0;
    const ParamInfo& p = paramInfo(t);
    return snprintf(out, static_cast<size_t>(cap), "%.*f", p.decimals,
                    static_cast<double>(value));
}

}  // namespace mixn
