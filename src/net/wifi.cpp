// WiFi istemci + NTP. Ag bilgisi NVS "mixn_wifi" (ssid, pass).
#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp_sntp.h>
#include <string.h>

#include "net/net.h"

namespace net {

namespace {
constexpr const char* kNs = "mixn_wifi";
// Saat dilimi (POSIX TZ). Simdilik Turkiye (UTC+3, yaz saati yok) - U12.
constexpr const char* kTz = "<+03>-3";
constexpr uint32_t kRetryMs = 30000;    // bagli degilse bu aralikla yeniden dene
constexpr uint32_t kReasonGraceMs = 8000;  // ilk denemede hata gostermeden once bekle

char g_ssid[33] = "";
char g_pass[65] = "";
char g_ip[16] = "";
uint32_t g_beginMs = 0;
uint32_t g_lastTryMs = 0;
volatile uint8_t g_lastReason = 0;  // son kopma nedeni (WiFi olay gorevinden)
volatile bool g_ntpSynced = false;
bool g_scanning = false;

void onDisconnect(arduino_event_id_t, arduino_event_info_t info) {
    // kendi disconnect() cagrimiz (yeniden deneme) hata sayilmasin
    if (info.wifi_sta_disconnected.reason == WIFI_REASON_ASSOC_LEAVE) return;
    g_lastReason = info.wifi_sta_disconnected.reason;
}

void onNtp(struct timeval*) { g_ntpSynced = true; }

void startConnect(uint32_t nowMs) {
    if (!g_ssid[0]) return;
    g_lastReason = 0;
    g_beginMs = g_lastTryMs = nowMs;
    WiFi.begin(g_ssid, g_pass[0] ? g_pass : nullptr);
    Serial.printf("[wifi] baglaniyor: %s\n", g_ssid);
}
}  // namespace

void wifiBegin() {
    Preferences p;
    if (p.begin(kNs, /*readOnly=*/true)) {
        p.getString("ssid", g_ssid, sizeof(g_ssid));
        p.getString("pass", g_pass, sizeof(g_pass));
        p.end();
    }
    WiFi.persistent(false);  // kendi NVS kaydimiz var
    WiFi.mode(WIFI_STA);
    WiFi.setHostname("mixn-ultra");
    WiFi.setAutoReconnect(true);
    WiFi.onEvent(onDisconnect, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
    sntp_set_time_sync_notification_cb(onNtp);
    configTzTime(kTz, "pool.ntp.org", "time.google.com");
    startConnect(millis());
}

void wifiTick(uint32_t nowMs) {
    if (!g_ssid[0]) return;
    if (WiFi.status() == WL_CONNECTED) {
        if (!g_ip[0]) {
            strncpy(g_ip, WiFi.localIP().toString().c_str(), sizeof(g_ip) - 1);
            Serial.printf("[wifi] bagli: %s  %s  %d dBm\n", g_ssid, g_ip, WiFi.RSSI());
        }
        return;
    }
    g_ip[0] = '\0';
    if (!g_scanning && nowMs - g_lastTryMs >= kRetryMs) {
        WiFi.disconnect();
        startConnect(nowMs);
    }
}

WifiState wifiState() {
    if (!g_ssid[0]) return WifiState::NotConfigured;
    if (WiFi.status() == WL_CONNECTED) return WifiState::Connected;
    if (millis() - g_beginMs < kReasonGraceMs) return WifiState::Connecting;
    switch (g_lastReason) {
        case 0: return WifiState::Connecting;
        case WIFI_REASON_AUTH_FAIL:
        case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
        case WIFI_REASON_HANDSHAKE_TIMEOUT:
        case WIFI_REASON_MIC_FAILURE:
            return WifiState::WrongPassword;
        case WIFI_REASON_NO_AP_FOUND: return WifiState::NotFound;
        default: return WifiState::Failed;
    }
}

bool wifiConfigured() { return g_ssid[0] != '\0'; }
const char* wifiSsid() { return g_ssid; }
int wifiRssi() { return WiFi.status() == WL_CONNECTED ? WiFi.RSSI() : 0; }
const char* wifiIp() { return g_ip; }

void wifiConnect(const char* ssid, const char* pass) {
    strncpy(g_ssid, ssid ? ssid : "", sizeof(g_ssid) - 1);
    g_ssid[sizeof(g_ssid) - 1] = '\0';
    strncpy(g_pass, pass ? pass : "", sizeof(g_pass) - 1);
    g_pass[sizeof(g_pass) - 1] = '\0';
    Preferences p;
    if (p.begin(kNs, /*readOnly=*/false)) {
        p.putString("ssid", g_ssid);
        p.putString("pass", g_pass);
        p.end();
    }
    g_ip[0] = '\0';
    WiFi.disconnect();
    startConnect(millis());
}

void wifiForget() {
    g_ssid[0] = g_pass[0] = g_ip[0] = '\0';
    Preferences p;
    if (p.begin(kNs, /*readOnly=*/false)) {
        p.clear();
        p.end();
    }
    WiFi.disconnect();
}

void wifiScanStart() {
    if (g_scanning) return;
    WiFi.scanDelete();
    g_scanning = WiFi.scanNetworks(/*async=*/true, /*show_hidden=*/false) == WIFI_SCAN_RUNNING;
}

int wifiScanResults(WifiAp* out, int cap) {
    const int16_t n = WiFi.scanComplete();
    if (n == WIFI_SCAN_RUNNING) return -1;
    g_scanning = false;
    if (n < 0) return 0;
    int k = 0;
    for (int i = 0; i < n; ++i) {
        const String s = WiFi.SSID(i);
        if (s.isEmpty() || s.length() > 32) continue;
        const int8_t rssi = static_cast<int8_t>(WiFi.RSSI(i));
        int j = 0;
        while (j < k && strcmp(out[j].ssid, s.c_str()) != 0) ++j;
        if (j < k) {  // ayni ad (coklu erisim noktasi): en gucluyu tut
            if (rssi > out[j].rssi) out[j].rssi = rssi;
            continue;
        }
        if (k == cap) continue;
        strncpy(out[k].ssid, s.c_str(), sizeof(out[k].ssid) - 1);
        out[k].ssid[sizeof(out[k].ssid) - 1] = '\0';
        out[k].rssi = rssi;
        out[k].secure = WiFi.encryptionType(i) != WIFI_AUTH_OPEN;
        ++k;
    }
    // RSSI'ye gore azalan (kucuk liste: ekleme siralamasi)
    for (int i = 1; i < k; ++i) {
        WifiAp t = out[i];
        int j = i;
        while (j > 0 && out[j - 1].rssi < t.rssi) {
            out[j] = out[j - 1];
            --j;
        }
        out[j] = t;
    }
    return k;
}

bool takeNtpSynced() {
    if (!g_ntpSynced) return false;
    g_ntpSynced = false;
    return true;
}

}  // namespace net
