#pragma once
// Ag servisleri: WiFi + NTP (wifi.cpp) ve AquaWiz bulut istemcisi (aquawiz.cpp).
// Arayuz sadece bu basligi kullanir; uisim'de tools/uisim/sim_net.cpp taklit eder.
// Butun fonksiyonlar ANA DONGU thread'inden cagrilir (LVGL ile ayni). HTTPS istekleri
// ayri FreeRTOS gorevinde calisir; sonuclar awSnapshot()/awReadings() ile kopyalanir.
#include <stddef.h>
#include <stdint.h>
#include <time.h>

#include "model/aquawiz.h"

namespace net {

// ---------------- WiFi ----------------
enum class WifiState : uint8_t {
    NotConfigured,  // kayitli ag yok
    Connecting,
    Connected,
    WrongPassword,  // dogrulama hatasi (yeniden denemeye devam eder)
    NotFound,       // ag gorunmuyor
    Failed,         // diger
};

struct WifiAp {
    char ssid[33];
    int8_t rssi;
    bool secure;
};

void wifiBegin();
void wifiTick(uint32_t nowMs);

WifiState wifiState();
bool wifiConfigured();
const char* wifiSsid();  // kayitli ag adi ("" yoksa)
int wifiRssi();          // bagliyken dBm, degilse 0
const char* wifiIp();    // "192.168.1.20" ya da ""

// Kaydeder ve baglanir. pass bos olabilir (acik ag).
void wifiConnect(const char* ssid, const char* pass);
void wifiForget();

// Ag tarama (arka planda). wifiScanResults: -1 suruyor, >=0 bulunan (RSSI'ye gore,
// tekrarsiz, gizli aglar haric).
void wifiScanStart();
int wifiScanResults(WifiAp* out, int cap);

// NTP ile saat geldiyse bir kez true (ana dongu TimeService'e haber verir).
bool takeNtpSynced();

// ---------------- AquaWiz ----------------
enum class AwState : uint8_t {
    NotConfigured,  // hesap/seri girilmedi
    WaitingWifi,
    LoggingIn,
    Fetching,
    Ok,
    LoginFailed,   // kullanici/sifre hatasi (awLoginError)
    AuthRejected,  // token reddedildi (401/403): kendiliginden tekrar giris YOK (U11)
    NetError,      // ag/sunucu hatasi, kendisi tekrar dener
};

struct AwSnapshot {
    AwState state = AwState::NotConfigured;
    mixn::aw::LoginError loginError = mixn::aw::LoginError::None;
    int httpCode = 0;  // son hatali istegin kodu (ag hatasinda <0)
    bool hasReading = false;
    mixn::aw::Reading latest;  // en yeni olcum
    bool hasInfo = false;
    mixn::aw::DeviceInfo info;
    float todayDoseMl = NAN;   // yerel gece yarisindan beri, bilinmiyorsa NAN
    time_t lastOkTs = 0;       // son basarili sorgu
    time_t nextPollTs = 0;
    uint32_t version = 0;      // her degisiklikte artar (UI yeniden cizim icin)
};

// Bellekte tutulan olcum sayisi: ~7 gun x saatte 1.
constexpr int kAwMaxReadings = 192;

void awBegin();
void awTick(uint32_t nowMs);

bool awConfigured();
void awSnapshot(AwSnapshot& out);
// Eski -> yeni; en fazla cap. Donen: yazilan sayi.
int awReadings(mixn::aw::Reading* out, int cap);

const char* awUser();
const char* awSerial();
bool awHasPassword();

// Hesabi kaydeder ve GIRIS YAPAR (kullanici istegi). pass nullptr/"" ise kayitli sifre.
void awSetAccount(const char* user, const char* pass, const char* serial);
// Kayitli bilgilerle yeniden giris (AuthRejected/LoginFailed sonrasi, kullanici istegi).
void awReconnect();
// Hemen sorgula (giris yapmaz).
void awRefresh();
// Hesap, sifre, token ve olcumleri siler.
void awForget();

}  // namespace net
