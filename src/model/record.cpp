#include "model/record.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace mixn {

namespace {

// note icindeki ayirici / satir sonu karakterlerini bosluga cevirir.
void sanitizeNote(char* dst, int cap, const char* src) {
    int j = 0;
    for (int i = 0; src && src[i] && j < cap - 1; ++i) {
        char c = src[i];
        if (c == ';' || c == '\n' || c == '\r') c = ' ';
        dst[j++] = c;
    }
    dst[j] = '\0';
}

}  // namespace

int Record::toCsv(char* out, int cap) const {
    if (!out || cap <= 0) return -1;
    char safeNote[sizeof(note)];
    sanitizeNote(safeNote, sizeof(safeNote), note);
    int n = snprintf(out, static_cast<size_t>(cap), "%u;%lld;%u;%.4f;%s",
                     id, static_cast<long long>(ts),
                     static_cast<unsigned>(type),
                     static_cast<double>(value), safeNote);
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

    // Alan 3: type
    p = end + 1;
    unsigned long type = strtoul(p, &end, 10);
    if (end == p || *end != ';') return false;
    if (type >= static_cast<unsigned>(ParamType::COUNT)) return false;

    // Alan 4: value
    p = end + 1;
    float value = strtof(p, &end);
    if (end == p || *end != ';') return false;

    // Alan 5: note (satir sonuna kadar)
    p = end + 1;

    out.id = static_cast<uint32_t>(id);
    out.ts = static_cast<int64_t>(ts);
    out.type = static_cast<ParamType>(type);
    out.value = value;
    sanitizeNote(out.note, sizeof(out.note), p);
    return true;
}

}  // namespace mixn
