#include "model/record.h"

#include <stdio.h>
#include <stdlib.h>

namespace mixn {

int Record::toCsv(char* out, int cap) const {
    if (!out || cap <= 0) return -1;
    int n = snprintf(out, static_cast<size_t>(cap), "%lu;%lu;%u;%.4f;",
                     static_cast<unsigned long>(id), static_cast<unsigned long>(ts),
                     static_cast<unsigned>(type), static_cast<double>(value));
    if (n < 0 || n >= cap) return -1;
    return n;
}

bool Record::fromCsv(const char* line, Record& out) {
    if (!line) return false;

    // Alan 1: id
    char* end = nullptr;
    unsigned long id = strtoul(line, &end, 10);
    if (end == line || *end != ';') return false;

    // Alan 2: ts
    const char* p = end + 1;
    long long ts = strtoll(p, &end, 10);
    if (end == p || *end != ';') return false;
    if (ts < 0 || ts > 0xFFFFFFFFLL) ts = 0;  // 32 bit disi -> bilinmiyor

    // Alan 3: type
    p = end + 1;
    unsigned long type = strtoul(p, &end, 10);
    if (end == p || *end != ';') return false;
    if (type >= static_cast<unsigned>(ParamType::COUNT)) return false;

    // Alan 4: value
    p = end + 1;
    float value = strtof(p, &end);
    if (end == p || *end != ';') return false;

    // Alan 5 (eski not) varsa yok sayilir.

    out.id = static_cast<uint32_t>(id);
    out.ts = static_cast<uint32_t>(ts);
    out.type = static_cast<ParamType>(type);
    out.value = value;
    return true;
}

}  // namespace mixn
