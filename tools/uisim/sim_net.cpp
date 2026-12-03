// uisim: net/ taklidi - WiFi bagli, AquaWiz 7 gunluk ornek olcumlerle (ag yok).
// Senaryo sim_main.cpp'den simAw*() ile degistirilir.
#include <math.h>
#include <string.h>
#include <time.h>

#include "Arduino.h"
#include "net/net.h"

using mixn::aw::LoginError;
using mixn::aw::Reading;

namespace {
char g_ssid[33] = "EvAgi";
char g_user[96] = "reefer";
char g_serial[32] = "KH1-00-04091";
bool g_hasPass = true;
uint32_t g_scanMs = 0;

net::AwSnapshot g_snap;
Reading g_rd[net::kAwMaxReadings];
int g_count = 0;

void generate() {
    const time_t now = time(nullptr);
    const time_t last = now - 35 * 60;  // son olcum 35 dk once
    g_count = 0;
    const int n = 7 * 24;
    for (int i = n - 1; i >= 0; --i) {
        Reading r;
        r.ts = last - static_cast<time_t>(i) * 3600;
        const double h = fmod(static_cast<double>(r.ts) / 3600.0, 24.0);
        const double noise = sin(r.ts * 0.37) * 0.03;
        r.kh = static_cast<float>(8.38 + 0.14 * sin((h - 6.0) / 24.0 * 2 * M_PI) + noise);
        r.ph = static_cast<float>(8.12 + 0.13 * sin((h - 9.0) / 24.0 * 2 * M_PI) + noise * 0.5);
        r.phO = r.ph + 0.07f;
        r.doseMl = r.kh < 8.35f ? static_cast<float>((8.35 - r.kh) * 16.0 * 1.2) : 0.0f;
        g_rd[g_count++] = r;
    }
    g_snap.hasReading = true;
    g_snap.latest = g_rd[g_count - 1];
    g_snap.hasInfo = true;
    g_snap.info.khTarget = 8.4f;
    g_snap.info.khDeviation = 0.3f;
    g_snap.info.probeRaw = 96;
    g_snap.info.remainingMl = 1450;
    g_snap.info.lowSolutionMl = 300;
    g_snap.info.mlPerDkh = 16;
    g_snap.info.intervalH = 1;
    struct tm t;
    localtime_r(&now, &t);
    t.tm_hour = t.tm_min = t.tm_sec = 0;
    const time_t midnight = mktime(&t);
    float sum = 0;
    for (int i = 0; i < g_count; ++i)
        if (g_rd[i].ts >= midnight) sum += g_rd[i].doseMl;
    g_snap.todayDoseMl = sum;
    g_snap.lastOkTs = now - 60;
    g_snap.nextPollTs = mixn::aw::nextPollTime(g_snap.latest.ts, now);
    g_snap.state = net::AwState::Ok;
    ++g_snap.version;
}
}  // namespace

// ---- senaryo kontrolu (sim_main.cpp) ----
void simAwConfigure(bool on) {
    if (on) {
        strcpy(g_user, "reefer");
        strcpy(g_serial, "KH1-00-04091");
        g_hasPass = true;
        generate();
    } else {
        g_user[0] = g_serial[0] = '\0';
        g_hasPass = false;
        g_count = 0;
        const uint32_t v = g_snap.version + 1;
        g_snap = net::AwSnapshot();
        g_snap.version = v;
    }
}
// Son olcumu degistir (gosterge uclari / renkler icin). NAN = olcum yok.
void simAwLatest(float kh, float ph) {
    if (isnan(kh)) {
        g_snap.hasReading = false;
        g_count = 0;
    } else {
        g_rd[g_count - 1].kh = kh;
        g_rd[g_count - 1].ph = ph;
        g_rd[g_count - 1].phO = ph + 0.07f;
        g_snap.latest = g_rd[g_count - 1];
    }
    ++g_snap.version;
}
void simAwState(net::AwState s, int http, LoginError e) {
    g_snap.state = s;
    g_snap.httpCode = http;
    g_snap.loginError = e;
    ++g_snap.version;
}

namespace net {

void wifiBegin() {}
void wifiTick(uint32_t) {}
WifiState wifiState() { return g_ssid[0] ? WifiState::Connected : WifiState::NotConfigured; }
bool wifiConfigured() { return g_ssid[0] != '\0'; }
const char* wifiSsid() { return g_ssid; }
int wifiRssi() { return -58; }
const char* wifiIp() { return "192.168.1.42"; }
void wifiConnect(const char* ssid, const char*) {
    strncpy(g_ssid, ssid, sizeof(g_ssid) - 1);
    printf("[sim] WiFi baglan: %s\n", ssid);
}
void wifiForget() { g_ssid[0] = '\0'; }
void wifiScanStart() { g_scanMs = millis(); }
int wifiScanResults(WifiAp* out, int cap) {
    if (millis() - g_scanMs < 1200) return -1;
    static const WifiAp kAps[] = {
        {"EvAgi", -58, true},        {"EvAgi_Misafir", -63, true}, {"TurkTelekom_ZT4K", -71, true},
        {"Kafe Free WiFi", -77, false}, {"SUPERONLINE_8E21", -82, true}, {"DIRECT-HP-Printer", -88, true},
    };
    int n = 0;
    for (const WifiAp& a : kAps) {
        if (n == cap) break;
        out[n++] = a;
    }
    return n;
}
bool takeNtpSynced() { return false; }

void awBegin() { generate(); }
void awTick(uint32_t) {}
bool awConfigured() { return g_user[0] && g_serial[0]; }
void awSnapshot(AwSnapshot& out) { out = g_snap; }
int awReadings(Reading* out, int cap) {
    const int n = g_count < cap ? g_count : cap;
    memcpy(out, g_rd + (g_count - n), sizeof(Reading) * n);
    return n;
}
const char* awUser() { return g_user; }
const char* awSerial() { return g_serial; }
bool awHasPassword() { return g_hasPass; }
void awSetAccount(const char* user, const char* pass, const char* serial) {
    strncpy(g_user, user, sizeof(g_user) - 1);
    strncpy(g_serial, serial, sizeof(g_serial) - 1);
    if (pass && *pass) g_hasPass = true;
    printf("[sim] AquaWiz hesap: %s / %s\n", user, serial);
    generate();
}
void awReconnect() { generate(); }
void awRefresh() { generate(); }
void awForget() { simAwConfigure(false); }

}  // namespace net
