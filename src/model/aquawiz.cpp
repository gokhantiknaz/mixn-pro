#include "model/aquawiz.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace mixn {
namespace aw {

namespace {

// Sayi ya da sayi metni ("8420") -> double.
bool num(JsonVariantConst v, double& out) {
    if (v.isNull()) return false;
    if (v.is<const char*>()) {
        const char* s = v.as<const char*>();
        if (!s || !*s) return false;
        char* end = nullptr;
        const double d = strtod(s, &end);
        if (end == s) return false;
        out = d;
        return isfinite(out);
    }
    if (v.is<double>() || v.is<long>() || v.is<int>()) {
        out = v.as<double>();
        return isfinite(out);
    }
    return false;
}

// Zaman damgasi: epoch ms / s (sayi ya da metin) ya da ISO metni.
time_t tsOf(JsonVariantConst v) {
    if (v.is<const char*>()) {
        const char* s = v.as<const char*>();
        if (s && strchr(s, '-')) return parseIso(s);
    }
    double d;
    if (!num(v, d) || d <= 0) return 0;
    if (d >= 1e11) d /= 1000.0;  // ms
    return static_cast<time_t>(d);
}

bool ieq(const char* a, const char* b) {
    if (!a || !b) return false;
    for (; *a && *b; ++a, ++b) {
        if (tolower(static_cast<unsigned char>(*a)) != tolower(static_cast<unsigned char>(*b)))
            return false;
    }
    return *a == *b;
}

bool icontains(const char* hay, const char* needle) {
    if (!hay || !needle) return false;
    const size_t n = strlen(needle);
    for (const char* p = hay; *p; ++p) {
        size_t i = 0;
        while (i < n && p[i] &&
               tolower(static_cast<unsigned char>(p[i])) ==
                   tolower(static_cast<unsigned char>(needle[i])))
            ++i;
        if (i == n) return true;
    }
    return false;
}

// Siralı (artan) dizide ts'e gore ekle; dolu ise en eskiyi at. Ayni ts -> guncelle.
void insertSorted(Reading* out, int cap, int& n, const Reading& r) {
    for (int i = 0; i < n; ++i) {
        if (out[i].ts == r.ts) {
            out[i] = r;
            return;
        }
    }
    if (n == cap) {
        if (r.ts <= out[0].ts) return;  // hepsinden eski
        memmove(out, out + 1, sizeof(Reading) * (n - 1));
        --n;
    }
    int i = n;
    while (i > 0 && out[i - 1].ts > r.ts) {
        out[i] = out[i - 1];
        --i;
    }
    out[i] = r;
    ++n;
}

JsonArrayConst findResults(JsonVariantConst root) {
    JsonArrayConst a = root["results"].as<JsonArrayConst>();
    if (!a.isNull()) return a;
    a = root["data"]["results"].as<JsonArrayConst>();
    return a;
}

bool isSettingsObject(JsonObjectConst o) {
    static const char* const kKeys[] = {"field8", "field10", "field15", "latest_ph", "field14"};
    for (const char* k : kKeys) {
        if (o.containsKey(k)) return true;
    }
    return false;
}

const char* serialOf(JsonObjectConst o) {
    static const char* const kKeys[] = {"serial", "device", "deviceSerial", "sn", "device_id"};
    for (const char* k : kKeys) {
        const char* s = o[k].as<const char*>();
        if (s && *s) return s;
    }
    return nullptr;
}

void collectSettings(JsonVariantConst v, int depth, JsonObjectConst* found, int cap, int& n) {
    if (depth > 4 || n >= cap) return;
    if (v.is<JsonObjectConst>()) {
        JsonObjectConst o = v.as<JsonObjectConst>();
        if (isSettingsObject(o)) found[n++] = o;
        for (JsonPairConst kv : o) collectSettings(kv.value(), depth + 1, found, cap, n);
    } else if (v.is<JsonArrayConst>()) {
        for (JsonVariantConst e : v.as<JsonArrayConst>()) collectSettings(e, depth + 1, found, cap, n);
    }
}

bool findToken(JsonVariantConst v, int depth, char* out, size_t cap) {
    if (depth > 4) return false;
    if (v.is<JsonObjectConst>()) {
        JsonObjectConst o = v.as<JsonObjectConst>();
        const char* t = o["access_token"].as<const char*>();
        if (t && strlen(t) > 20 && strlen(t) < cap) {
            strcpy(out, t);
            return true;
        }
        for (JsonPairConst kv : o) {
            if (findToken(kv.value(), depth + 1, out, cap)) return true;
        }
    } else if (v.is<JsonArrayConst>()) {
        for (JsonVariantConst e : v.as<JsonArrayConst>()) {
            if (findToken(e, depth + 1, out, cap)) return true;
        }
    }
    return false;
}

// Howard Hinnant days_from_civil: 1970-01-01'den gun sayisi.
long daysFromCivil(int y, unsigned m, unsigned d) {
    y -= m <= 2;
    const long era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = static_cast<unsigned>(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + static_cast<long>(doe) - 719468;
}

}  // namespace

int mlPerDkhFromField5(const char* serial, long field5) {
    if (field5 <= 0) return -1;
    const bool kh1 = serial && (strncmp(serial, "KH1", 3) == 0 || strncmp(serial, "kh1", 3) == 0);
    const long ml = kh1 ? field5 : field5 / 1000;
    return (ml > 0 && ml < 100000) ? static_cast<int>(ml) : -1;
}

int parseGraph(JsonVariantConst root, time_t now, int mlPerDkh, Reading* out, int cap) {
    if (!out || cap <= 0) return 0;
    JsonArrayConst rows = findResults(root);
    if (rows.isNull()) return 0;
    int n = 0;
    for (JsonVariantConst row : rows) {
        // Sadece [zaman, {alanlar}] satirlari; ozet nesneleri atlanir.
        JsonArrayConst a = row.as<JsonArrayConst>();
        if (a.isNull() || a.size() < 2) continue;
        JsonObjectConst f = a[1].as<JsonObjectConst>();
        if (f.isNull()) continue;
        Reading r;
        r.ts = tsOf(a[0]);
        if (r.ts <= 0) continue;
        if (now > 0 && r.ts > now + kFutureSlackS) continue;

        double v;
        if (!num(f["field22"], v)) continue;
        r.kh = static_cast<float>(v / 1000.0);
        if (!(r.kh >= kKhMin && r.kh <= kKhMax)) continue;
        if (num(f["field27"], v) && v / 1000.0 >= 4.0 && v / 1000.0 <= 12.0)
            r.ph = static_cast<float>(v / 1000.0);
        if (num(f["field28"], v) && v / 1000.0 >= 4.0 && v / 1000.0 <= 12.0)
            r.phO = static_cast<float>(v / 1000.0);
        if (num(f["field26"], v) && v >= 0.0) {
            if (v == 0.0)
                r.doseMl = 0.0f;
            else if (mlPerDkh > 0)
                r.doseMl = static_cast<float>(v * mlPerDkh / 1000.0);
        }
        insertSorted(out, cap, n, r);
    }
    return n;
}

bool parseDeviceInfo(JsonVariantConst root, const char* serial, DeviceInfo& out) {
    JsonObjectConst found[6];
    int n = 0;
    collectSettings(root, 0, found, 6, n);
    if (n == 0) return false;
    JsonObjectConst o = found[0];
    for (int i = 0; i < n; ++i) {
        if (ieq(serialOf(found[i]), serial)) {
            o = found[i];
            break;
        }
    }

    DeviceInfo d;
    double v;
    if (num(o["field8"], v) && v > 0) d.khTarget = static_cast<float>(v / 1000.0);
    if (num(o["field15"], v) && v >= 0) d.khDeviation = static_cast<float>(v / 1000.0);
    if (num(o["latest_ph"], v) && v >= 0) d.probeRaw = static_cast<int>(v);
    if (num(o["field14"], v) && v >= 0) d.remainingMl = static_cast<int>(v);
    if (num(o["field16"], v) && v >= 0) d.lowSolutionMl = static_cast<int>(v);
    if (num(o["field5"], v)) d.mlPerDkh = mlPerDkhFromField5(serial, static_cast<long>(v));
    if (num(o["field13"], v) && v >= 10000 && v < 100000)
        d.intervalH = static_cast<int>(v) / 10000;
    out = d;
    return true;
}

bool findAccessToken(JsonVariantConst root, char* out, size_t cap) {
    if (!out || cap == 0) return false;
    return findToken(root, 0, out, cap);
}

void formatIsoUtc(time_t t, char* out, size_t cap) {
    struct tm g;
#ifdef _WIN32
    gmtime_s(&g, &t);
#else
    gmtime_r(&t, &g);
#endif
    snprintf(out, cap, "%04d-%02d-%02dT%02d:%02d:%02d.000Z", g.tm_year + 1900, g.tm_mon + 1,
             g.tm_mday, g.tm_hour, g.tm_min, g.tm_sec);
}

time_t parseIso(const char* s) {
    if (!s) return 0;
    int y, mo, d, h = 0, mi = 0, se = 0;
    int used = 0;
    if (sscanf(s, "%4d-%2d-%2d%n", &y, &mo, &d, &used) != 3) return 0;
    const char* p = s + used;
    if (*p == 'T' || *p == ' ') {
        int u2 = 0;
        if (sscanf(p + 1, "%2d:%2d:%2d%n", &h, &mi, &se, &u2) != 3) return 0;
        p += 1 + u2;
        if (*p == '.') {
            ++p;
            while (isdigit(static_cast<unsigned char>(*p))) ++p;
        }
    }
    if (mo < 1 || mo > 12 || d < 1 || d > 31 || h > 23 || mi > 59 || se > 60) return 0;
    long off = 0;
    if (*p == '+' || *p == '-') {
        int oh = 0, om = 0;
        if (sscanf(p + 1, "%2d:%2d", &oh, &om) < 1) return 0;
        off = (oh * 3600L + om * 60L) * (*p == '-' ? -1 : 1);
    }
    const long days = daysFromCivil(y, static_cast<unsigned>(mo), static_cast<unsigned>(d));
    return static_cast<time_t>(days * 86400L + h * 3600L + mi * 60L + se - off);
}

time_t nextPollTime(time_t lastMeas, time_t now) {
    constexpr time_t kFirst = 17 * 60;
    constexpr time_t kStep = 15 * 60;
    constexpr time_t kMinAhead = 60;
    if (lastMeas <= 0 || lastMeas > now + kFutureSlackS) return now + kStep;
    time_t t = lastMeas + kFirst;
    if (t < now + kMinAhead) {
        const time_t k = (now + kMinAhead - t + kStep - 1) / kStep;
        t += k * kStep;
    }
    return t;
}

int probeHealthPercent(int probeRaw) {
    if (probeRaw < 0) return -2;
    if (probeRaw < 100) return probeRaw;
    if (probeRaw < 1000) return 100;
    return -1;
}

LoginError classifyLoginError(const char* body) {
    if (!body || !*body) return LoginError::Other;
    if (icontains(body, "user not found")) return LoginError::UserNotFound;
    if (icontains(body, "wrong password")) return LoginError::WrongPassword;
    return LoginError::Other;
}

void dailyDoses(const Reading* r, int n, time_t todayStart, DayDose* out, int days) {
    for (int d = 0; d < days; ++d) {
        out[d].start = todayStart - static_cast<time_t>(d) * kDayS;
        out[d].ml = 0.0f;
        out[d].count = 0;
    }
    for (int i = 0; i < n; ++i) {
        if (r[i].ts >= todayStart + kDayS) continue;  // gelecek (olmamali)
        const time_t back = todayStart - r[i].ts;     // bugun icin <= 0
        const int d = back <= 0 ? 0 : static_cast<int>((back + kDayS - 1) / kDayS);
        if (d >= days) continue;
        ++out[d].count;
        out[d].ml += r[i].doseMl;  // NAN bulasir: o gun bilinmiyor
    }
}

float avgDailyDose(const Reading* r, int n, time_t now, int days) {
    if (days <= 0) return NAN;
    const time_t start = now - static_cast<time_t>(days) * kDayS;
    float sum = 0.0f;
    time_t first = 0;
    for (int i = 0; i < n; ++i) {
        if (r[i].ts <= start || r[i].ts > now) continue;
        if (first == 0) first = r[i].ts;
        if (isnan(r[i].doseMl)) return NAN;
        sum += r[i].doseMl;
    }
    if (first == 0) return NAN;
    // saatlik olcumde ilk olcum pencere basindan biraz sonra duser: o kadarini say
    const time_t from = (first - start <= 3 * 3600) ? start : first;
    const time_t covered = now - from;
    if (covered < 12 * 3600) return NAN;
    return sum * static_cast<float>(kDayS) / static_cast<float>(covered);
}

}  // namespace aw
}  // namespace mixn
