#pragma once
// uisim: her derleme birimine -include ile eklenir. MinGW'de olmayan POSIX parcalari.
#ifdef __cplusplus
#include <sys/time.h>
#include <time.h>
extern "C" int settimeofday(const struct timeval* tv, const void* tz);
static inline struct tm* localtime_r(const time_t* t, struct tm* out) {
    return localtime_s(out, t) == 0 ? out : nullptr;
}
#endif
