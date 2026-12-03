// AquaWiz bulut istemcisi (U6, U8, U11). Salt okunur: cihaz ayarlarina YAZMAZ.
// HTTPS istekleri ayri FreeRTOS gorevinde; arayuz awSnapshot()/awReadings() ile okur.
//
// Oturum kurali (U11, AquaWiz Notifier deneyimi): AquaWiz ayni hesapla yeni giris
// yapilinca eski oturumu dusurebilir. Bu yuzden giris SADECE kullanici isteyince
// (awSetAccount / awReconnect) yapilir; 401/403 gelirse sorgu durur, kendiliginden
// tekrar giris YAPILMAZ - ekranda "Yeniden baglan" cikar.
#include <Arduino.h>
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_heap_caps.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#include <string.h>

#include "net/certs.h"
#include "net/net.h"

namespace net {

using mixn::aw::DeviceInfo;
using mixn::aw::LoginError;
using mixn::aw::Reading;

namespace {

constexpr const char* kNs = "mixn_aw";
constexpr const char* kBase = "https://server.aquawiz.net/api/v1";
constexpr time_t kMinValidTime = 1735689600;     // 2025-01-01: saat ayarli mi
constexpr time_t kHistoryS = 7 * 86400;          // ilk yuklemede istenen gecmis
constexpr time_t kInfoEveryS = 6 * 3600;         // cihaz ayarlarini tazeleme
constexpr size_t kMaxBody = 256 * 1024;          // yanit siniri

// ---- PSRAM yardimcilari ----
struct PsAllocator {
    void* allocate(size_t n) { return heap_caps_malloc(n, MALLOC_CAP_SPIRAM); }
    void deallocate(void* p) { heap_caps_free(p); }
    void* reallocate(void* p, size_t n) { return heap_caps_realloc(p, n, MALLOC_CAP_SPIRAM); }
};
using PsDoc = BasicJsonDocument<PsAllocator>;

// HTTPClient::writeToStream hedefi: yaniti (chunked cozulmus) PSRAM'e biriktirir.
class BufStream : public Stream {
   public:
    ~BufStream() { heap_caps_free(buf_); }
    size_t write(uint8_t c) override { return write(&c, 1); }
    size_t write(const uint8_t* p, size_t n) override {
        if (len_ + n + 1 > kMaxBody) return 0;
        if (len_ + n + 1 > cap_) {
            size_t nc = cap_ ? cap_ * 2 : 4096;
            while (nc < len_ + n + 1) nc *= 2;
            void* nb = heap_caps_realloc(buf_, nc, MALLOC_CAP_SPIRAM);
            if (!nb) return 0;
            buf_ = static_cast<char*>(nb);
            cap_ = nc;
        }
        memcpy(buf_ + len_, p, n);
        len_ += n;
        buf_[len_] = '\0';
        return n;
    }
    int available() override { return 0; }
    int read() override { return -1; }
    int peek() override { return -1; }
    void flush() override {}
    char* data() { return buf_; }
    size_t size() const { return len_; }

   private:
    char* buf_ = nullptr;
    size_t len_ = 0;
    size_t cap_ = 0;
};

// ---- paylasilan durum (g_mtx ile) ----
SemaphoreHandle_t g_mtx = nullptr;
TaskHandle_t g_task = nullptr;

char g_user[96] = "";
char g_pass[96] = "";
char g_serial[32] = "";
char g_token[1600] = "";
bool g_loginReq = false;
bool g_refreshReq = false;

AwSnapshot g_snap;
Reading g_readings[kAwMaxReadings];
int g_count = 0;
time_t g_infoTs = 0;

struct Lock {
    Lock() { xSemaphoreTake(g_mtx, portMAX_DELAY); }
    ~Lock() { xSemaphoreGive(g_mtx); }
};

void setStateLocked(AwState s) {
    if (g_snap.state != s) {
        g_snap.state = s;
        ++g_snap.version;
        Serial.printf("[aw] durum %u\n", static_cast<unsigned>(s));
    }
}
void setState(AwState s) {
    Lock l;
    setStateLocked(s);
}

void saveStr(const char* key, const char* v) {
    Preferences p;
    if (p.begin(kNs, /*readOnly=*/false)) {
        p.putString(key, v);
        p.end();
    }
}

void urlEncode(const char* in, char* out, size_t cap) {
    static const char* kHex = "0123456789ABCDEF";
    size_t k = 0;
    for (; *in && k + 4 < cap; ++in) {
        const unsigned char c = static_cast<unsigned char>(*in);
        if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            out[k++] = static_cast<char>(c);
        } else {
            out[k++] = '%';
            out[k++] = kHex[c >> 4];
            out[k++] = kHex[c & 15];
        }
    }
    out[k] = '\0';
}

// Tek HTTPS istegi. Donen: HTTP kodu ya da <0 (HTTPClient hata kodu).
int httpDo(const char* method, const char* url, const char* body, const char* token,
           BufStream& out) {
    WiFiClientSecure client;
    client.setCACert(kAwRootCa);
    HTTPClient http;
    http.setConnectTimeout(15000);
    http.setTimeout(20000);
    http.setReuse(false);
    if (!http.begin(client, url)) return HTTPC_ERROR_CONNECTION_REFUSED;
    http.setUserAgent("MixN-Pro");
    http.addHeader("Accept", "application/json");
    http.addHeader("Content-Type", "application/json");
    if (token && *token) {
        String auth = "Bearer ";
        auth += token;
        http.addHeader("Authorization", auth);
    }
    const int code = body ? http.sendRequest(method, (uint8_t*)body, strlen(body))
                          : http.sendRequest(method);
    if (code > 0) http.writeToStream(&out);
    http.end();
    return code;
}

bool parseJson(BufStream& b, PsDoc& doc) {
    if (!b.data()) return false;
    const DeserializationError e = deserializeJson(doc, b.data(), b.size());
    if (e) Serial.printf("[aw] JSON hatasi: %s (%u bayt)\n", e.c_str(), (unsigned)b.size());
    return !e;
}

// ---- adimlar (gorev thread'i) ----

void doLogin(const char* user, const char* pass) {
    setState(AwState::LoggingIn);
    char body[320];
    {
        StaticJsonDocument<384> req;
        req["user"] = user;
        req["password"] = pass;
        req["token"]["access_token"] = "";
        serializeJson(req, body, sizeof(body));
    }
    char url[128];
    snprintf(url, sizeof(url), "%s/KH/auth", kBase);
    BufStream resp;
    const int code = httpDo("POST", url, body, nullptr, resp);
    memset(body, 0, sizeof(body));  // sifre bellekte kalmasin

    char token[sizeof(g_token)] = "";
    if (code == 200) {
        PsDoc doc(16384);
        if (parseJson(resp, doc)) mixn::aw::findAccessToken(doc.as<JsonVariantConst>(), token, sizeof(token));
    }
    Lock l;
    if (token[0]) {
        strcpy(g_token, token);
        saveStr("token", g_token);
        g_snap.loginError = LoginError::None;
        g_snap.httpCode = 0;
        g_snap.nextPollTs = 0;  // hemen sorgula
        g_infoTs = 0;
        Serial.println("[aw] giris tamam");
        setStateLocked(AwState::Fetching);
    } else {
        g_snap.loginError = code > 0 ? mixn::aw::classifyLoginError(resp.data()) : LoginError::Other;
        g_snap.httpCode = code;
        Serial.printf("[aw] giris basarisiz: HTTP %d\n", code);
        setStateLocked(code > 0 && code < 500 ? AwState::LoginFailed : AwState::NetError);
    }
}

// 401/403: token gecersiz. Sorgu durur, kullanici "Yeniden baglan" der.
void authRejected(int code) {
    Lock l;
    g_token[0] = '\0';
    saveStr("token", "");
    g_snap.httpCode = code;
    Serial.printf("[aw] token reddedildi (HTTP %d) - giris bekleniyor\n", code);
    setStateLocked(AwState::AuthRejected);
}

void netError(int code, time_t now) {
    Lock l;
    g_snap.httpCode = code;
    // 2, 4, 8, 15 dk
    static int s_fails = 0;
    s_fails = g_snap.state == AwState::NetError ? s_fails + 1 : 0;
    const time_t wait = s_fails >= 3 ? 900 : (120 << s_fails);
    g_snap.nextPollTs = now + wait;
    Serial.printf("[aw] ag/sunucu hatasi %d, %ld s sonra tekrar\n", code, (long)wait);
    setStateLocked(AwState::NetError);
}

// Yeni olcumleri g_readings'e kat (artan, tekrarsiz, en yeni kAwMaxReadings, 8 gun).
void mergeLocked(const Reading* in, int n, time_t now) {
    for (int i = 0; i < n; ++i) {
        const Reading& r = in[i];
        int j = g_count - 1;
        while (j >= 0 && g_readings[j].ts > r.ts) --j;
        if (j >= 0 && g_readings[j].ts == r.ts) {
            g_readings[j] = r;
            continue;
        }
        if (g_count == kAwMaxReadings) {
            if (j < 0) continue;  // hepsinden eski
            memmove(g_readings, g_readings + 1, sizeof(Reading) * (g_count - 1));
            --g_count;
            --j;
        }
        memmove(g_readings + j + 2, g_readings + j + 1, sizeof(Reading) * (g_count - j - 1));
        g_readings[j + 1] = r;
        ++g_count;
    }
    int drop = 0;
    while (drop < g_count && g_readings[drop].ts < now - kHistoryS - 86400) ++drop;
    if (drop) {
        memmove(g_readings, g_readings + drop, sizeof(Reading) * (g_count - drop));
        g_count -= drop;
    }
}

float todayDoseLocked(time_t now) {
    struct tm t;
    localtime_r(&now, &t);
    t.tm_hour = t.tm_min = t.tm_sec = 0;
    const time_t midnight = mktime(&t);
    float sum = 0.0f;
    for (int i = 0; i < g_count; ++i) {
        if (g_readings[i].ts < midnight) continue;
        if (isnan(g_readings[i].doseMl)) return NAN;
        sum += g_readings[i].doseMl;
    }
    return sum;
}

void doFetch(const char* user, const char* serial, const char* token, time_t now) {
    setState(AwState::Fetching);
    char ser[64];
    urlEncode(serial, ser, sizeof(ser));
    char url[192];

    // 1) cihaz ayarlari (hedef KH, dozaj orani...) - seyrek
    bool infoDue;
    int mlPerDkh;
    time_t since;
    {
        Lock l;
        infoDue = !g_snap.hasInfo || now - g_infoTs >= kInfoEveryS;
        mlPerDkh = g_snap.hasInfo ? g_snap.info.mlPerDkh : -1;
        since = g_count > 0 ? g_readings[g_count - 1].ts - 2 * 3600 : now - kHistoryS;
        if (since < now - kHistoryS) since = now - kHistoryS;
    }
    if (infoDue) {
        snprintf(url, sizeof(url), "%s/KH/%s/all_field", kBase, ser);
        PsDoc req(2048);
        req["user"] = user;
        req["token"]["access_token"] = token;
        String body;
        serializeJson(req, body);
        BufStream resp;
        const int code = httpDo("POST", url, body.c_str(), token, resp);
        if (code == 401 || code == 403) return authRejected(code);
        DeviceInfo info;
        PsDoc doc(32768);
        if (code == 200 && parseJson(resp, doc) &&
            mixn::aw::parseDeviceInfo(doc.as<JsonVariantConst>(), serial, info)) {
            Lock l;
            g_snap.info = info;
            g_snap.hasInfo = true;
            g_infoTs = now;
            mlPerDkh = info.mlPerDkh;
            ++g_snap.version;
        } else {
            Serial.printf("[aw] all_field alinamadi: HTTP %d\n", code);  // olcume devam
        }
    }

    // 2) olcumler: grafik, en fazla 7 gun (yil sorgusu gunluk ortalama dondurur)
    char iso[32], isoEnc[48];
    mixn::aw::formatIsoUtc(since, iso, sizeof(iso));
    urlEncode(iso, isoEnc, sizeof(isoEnc));
    snprintf(url, sizeof(url), "%s/query/device/%s/graph?date=%s", kBase, ser, isoEnc);
    BufStream resp;
    const int code = httpDo("GET", url, nullptr, token, resp);
    if (code == 401 || code == 403) return authRejected(code);
    if (code != 200) return netError(code, now);

    PsDoc doc(resp.size() * 2 + 8192);
    if (!parseJson(resp, doc)) return netError(-100, now);
    static Reading tmp[kAwMaxReadings];
    const int n = mixn::aw::parseGraph(doc.as<JsonVariantConst>(), now, mlPerDkh, tmp, kAwMaxReadings);

    Lock l;
    mergeLocked(tmp, n, now);
    g_snap.hasReading = g_count > 0;
    if (g_count > 0) g_snap.latest = g_readings[g_count - 1];
    g_snap.todayDoseMl = todayDoseLocked(now);
    g_snap.lastOkTs = now;
    g_snap.httpCode = 0;
    g_snap.nextPollTs = mixn::aw::nextPollTime(g_snap.hasReading ? g_snap.latest.ts : 0, now);
    ++g_snap.version;
    Serial.printf("[aw] %d olcum geldi (toplam %d), son KH %.2f, sonraki sorgu %ld s sonra\n", n,
                  g_count, g_snap.hasReading ? (double)g_snap.latest.kh : 0.0,
                  (long)(g_snap.nextPollTs - now));
    setStateLocked(AwState::Ok);
}

void taskMain(void*) {
    static char user[sizeof(g_user)], pass[sizeof(g_pass)], serial[sizeof(g_serial)];
    static char token[sizeof(g_token)];
    for (;;) {
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(1000));

        bool login, refresh;
        time_t nextPoll;
        AwState st;
        {
            Lock l;
            strcpy(user, g_user);
            strcpy(pass, g_pass);
            strcpy(serial, g_serial);
            strcpy(token, g_token);
            login = g_loginReq;
            refresh = g_refreshReq;
            g_loginReq = g_refreshReq = false;
            nextPoll = g_snap.nextPollTs;
            st = g_snap.state;
        }
        if (!user[0] || !serial[0]) {
            setState(AwState::NotConfigured);
            continue;
        }
        const time_t now = time(nullptr);
        if (WiFi.status() != WL_CONNECTED || now < kMinValidTime) {
            // saat yoksa TLS sertifika tarihi dogrulanamaz -> NTP'yi bekle
            if (login || refresh) {
                Lock l;
                g_loginReq |= login;
                g_refreshReq |= refresh;
            }
            setState(AwState::WaitingWifi);
            continue;
        }
        if (login && pass[0]) {
            doLogin(user, pass);
            Lock l;
            strcpy(token, g_token);
            st = g_snap.state;
            nextPoll = g_snap.nextPollTs;
        }
        memset(pass, 0, sizeof(pass));
        if (!token[0]) {
            // giris gerekli; LoginFailed / NetError(giris) durumunu koru
            if (st != AwState::LoginFailed && st != AwState::NetError) setState(AwState::AuthRejected);
            continue;
        }
        if (st == AwState::WaitingWifi || st == AwState::NotConfigured) setState(AwState::Fetching);
        if (refresh || now >= nextPoll) doFetch(user, serial, token, now);
    }
}

void wake() {
    if (g_task) xTaskNotifyGive(g_task);
}

}  // namespace

void awBegin() {
    g_mtx = xSemaphoreCreateMutex();
    Preferences p;
    if (p.begin(kNs, /*readOnly=*/true)) {
        p.getString("user", g_user, sizeof(g_user));
        p.getString("pass", g_pass, sizeof(g_pass));
        p.getString("serial", g_serial, sizeof(g_serial));
        p.getString("token", g_token, sizeof(g_token));
        p.end();
    }
    g_snap.state = (g_user[0] && g_serial[0]) ? AwState::WaitingWifi : AwState::NotConfigured;
    Serial.printf("[aw] hesap %s, seri %s, token %s\n", g_user[0] ? "var" : "yok",
                  g_serial[0] ? g_serial : "-", g_token[0] ? "var" : "yok");
    // TLS el sikismasi ~8 KB yigin ister. Cekirdek 0 (WiFi ile ayni; arayuz cekirdek 1).
    xTaskCreatePinnedToCore(taskMain, "aquawiz", 12288, nullptr, 1, &g_task, 0);
}

void awTick(uint32_t) {}

bool awConfigured() {
    Lock l;
    return g_user[0] && g_serial[0];
}

void awSnapshot(AwSnapshot& out) {
    Lock l;
    out = g_snap;
}

int awReadings(Reading* out, int cap) {
    Lock l;
    const int n = g_count < cap ? g_count : cap;
    memcpy(out, g_readings + (g_count - n), sizeof(Reading) * n);
    return n;
}

const char* awUser() { return g_user; }      // ana thread disinda yazilmaz
const char* awSerial() { return g_serial; }
bool awHasPassword() { return g_pass[0] != '\0'; }

void awSetAccount(const char* user, const char* pass, const char* serial) {
    {
        Lock l;
        const bool changedDevice = strcmp(serial ? serial : "", g_serial) != 0 ||
                                   strcmp(user ? user : "", g_user) != 0;
        strncpy(g_user, user ? user : "", sizeof(g_user) - 1);
        strncpy(g_serial, serial ? serial : "", sizeof(g_serial) - 1);
        if (pass && *pass) strncpy(g_pass, pass, sizeof(g_pass) - 1);
        if (changedDevice) {
            const uint32_t v = g_snap.version;  // surum hep artsin (UI karsilastirir)
            g_count = 0;
            g_snap = AwSnapshot();
            g_snap.version = v;
            g_infoTs = 0;
        }
        g_token[0] = '\0';
        g_loginReq = true;
        g_snap.loginError = LoginError::None;
        ++g_snap.version;
    }
    Preferences p;
    if (p.begin(kNs, /*readOnly=*/false)) {
        p.putString("user", g_user);
        p.putString("pass", g_pass);
        p.putString("serial", g_serial);
        p.putString("token", "");
        p.end();
    }
    wake();
}

void awReconnect() {
    {
        Lock l;
        g_loginReq = true;
        g_snap.loginError = LoginError::None;
    }
    wake();
}

void awRefresh() {
    {
        Lock l;
        g_refreshReq = true;
    }
    wake();
}

void awForget() {
    {
        Lock l;
        g_user[0] = g_pass[0] = g_serial[0] = g_token[0] = '\0';
        const uint32_t v = g_snap.version + 1;
        g_count = 0;
        g_snap = AwSnapshot();
        g_snap.version = v;
        g_infoTs = 0;
        g_loginReq = g_refreshReq = false;
    }
    Preferences p;
    if (p.begin(kNs, /*readOnly=*/false)) {
        p.clear();
        p.end();
    }
    wake();
}

}  // namespace net
