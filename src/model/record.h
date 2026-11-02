#pragma once
#include <stdint.h>

#include "model/parameter.h"

namespace mixn {

// Tek bir olcum kaydi. Arduino'ya bagimsiz.
struct Record {
    uint32_t id = 0;
    int64_t ts = 0;                 // unix epoch saniye, 0 = bilinmiyor
    ParamType type = ParamType::KH;
    float value = 0.0f;             // parametrenin dahili biriminde
    char note[32] = {0};

    // Dahili saklama satiri:  id;ts;type;value;note\n
    // Not: ';' ayirici, note icinde ';' ve newline temizlenir.
    // Dondurulen: yazilan karakter sayisi (sonlandirici haric), hata -1.
    int toCsv(char* out, int cap) const;

    // Bir satiri ayristirir. Basari: true.
    static bool fromCsv(const char* line, Record& out);
};

}  // namespace mixn
