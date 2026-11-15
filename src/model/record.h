#pragma once
#include <stdint.h>

#include "model/parameter.h"

namespace mixn {

// Tek bir olcum kaydi. Arduino'ya bagimsiz.
// RAM'de 1000 kayit tutuldugu icin kompakt (16 bayt): not alani yok,
// zaman damgasi 32 bit (2106'ya kadar yeter).
struct Record {
    uint32_t id = 0;
    uint32_t ts = 0;                // unix epoch saniye, 0 = bilinmiyor
    float value = 0.0f;             // parametrenin dahili biriminde
    ParamType type = ParamType::KH;

    // Dahili saklama satiri:  id;ts;type;value;\n
    // Son alan (eski surumlerdeki not) bos yazilir; okurken yok sayilir.
    // Dondurulen: yazilan karakter sayisi (sonlandirici haric), hata -1.
    int toCsv(char* out, int cap) const;

    // Bir satiri ayristirir. Basari: true.
    static bool fromCsv(const char* line, Record& out);
};

static_assert(sizeof(Record) == 16, "Record RAM'de 16 bayt olmali (kCapacity x 16)");

}  // namespace mixn
