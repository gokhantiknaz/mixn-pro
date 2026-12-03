#pragma once
// AquaWiz bulut API yanitlarini cozumleme (U6, U8, U11). Arduino'dan bagimsiz -
// native testte calisir. HTTP/WiFi tarafi src/net/aquawiz.cpp.
//
// Sozlesme kaynagi: github.com/stevestokes/AquaWizNotificationsApp (MIT),
// docs/API_REVERSE_ENGINEERING.md - resmi Android APK'dan cozulmus, belgesiz API.
//   - Olcumler SADECE grafik yanitindan: results = [[epoch_ms, {field22, 26, 27, 28}], ...]
//     field22 = dKH x1000, field27 = pH x1000, field28 = pH(O) x1000,
//     field26 = dozaj talebi; ml = field26 x (1 dKH icin ml) / 1000.
//   - all_field yaniti sadece cihaz ayarlari icin (latest_* olcum diye KULLANILMAZ).
//   - Uzun aralik (yil) sorgusu gunluk ortalama dondurur -> en fazla birkac gunluk iste.
#include <ArduinoJson.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <time.h>

namespace mixn {
namespace aw {

struct Reading {
    time_t ts = 0;     // UTC epoch (s)
    float kh = NAN;    // dKH
    float ph = NAN;    // tank pH
    float phO = NAN;   // pH(O): tam havalandirilmis pH
    float doseMl = NAN;  // bu olcumde dozlanan ml; ayar bilinmiyorsa NAN

    float deltaPh() const { return ph - phO; }  // NAN girdi -> NAN
};

struct DeviceInfo {
    float khTarget = NAN;     // field8 / 1000
    float khDeviation = NAN;  // field15 / 1000 (e-posta uyari esigi, +/-)
    int probeRaw = -1;        // latest_ph: <100 saglik %, 100..999 saglikli, >=1000 ariza
    int remainingMl = -1;     // field14: kalan solusyon
    int lowSolutionMl = -1;   // field16: az solusyon uyari esigi
    int mlPerDkh = -1;        // field5'ten (modele gore): 1 dKH artis icin ml
    int intervalH = -1;       // field13 ilk hane: olcum araligi (saat)
};

// Kabul edilen KH araligi (AquaWiz Notifier ile ayni): disindakiler atilir.
constexpr float kKhMin = 2.0f;
constexpr float kKhMax = 20.0f;
// Cihaz saatine gore bu kadar ilerideki olcumler reddedilir.
constexpr time_t kFutureSlackS = 5 * 60;

// field5 -> "1 dKH icin ml". KH1: dogrudan ml. Diger modeller: ust 3 hane ml,
// alt 3 hane kalibrasyon. Gecersiz -> -1.
int mlPerDkhFromField5(const char* serial, long field5);

// Grafik yaniti -> olcumler, zamana gore artan, tekrarsiz. `now` <= 0 ise gelecek
// kontrolu yapilmaz. mlPerDkh < 0 ise doseMl NAN (field26 = 0 -> 0 ml).
// Dondurulen: out'a yazilan sayi (cap'ten fazlaysa EN YENI cap tanesi).
int parseGraph(JsonVariantConst root, time_t now, int mlPerDkh, Reading* out, int cap);

// all_field yaniti -> cihaz ayarlari. Bulunamazsa false.
bool parseDeviceInfo(JsonVariantConst root, const char* serial, DeviceInfo& out);

// Giris yanitindan access_token (kok ya da ic ice). Bulunamazsa false.
bool findAccessToken(JsonVariantConst root, char* out, size_t cap);

// Grafik sorgusu baslangic parametresi: "2026-12-02T08:00:00.000Z" (UTC).
void formatIsoUtc(time_t t, char* out, size_t cap);
// "2026-12-02T08:00:00Z" / ".000Z" / "+03:00" -> UTC epoch. Gecersiz -> 0.
time_t parseIso(const char* s);

// Bir sonraki sorgu zamani: son olcumden 17 dk sonra, sonra 15 dk adimlarla
// (AquaWiz saatte bir olcer; sonuc buluta birkac dakika gec duser).
// lastMeas <= 0 -> now + 15 dk. Sonuc en az now + 60 s.
time_t nextPollTime(time_t lastMeas, time_t now);

// Prob sagligi: 0..100 (%), ariza -1, bilinmiyor -2.
int probeHealthPercent(int probeRaw);

// ---- dozaj ozeti (U15) ----
constexpr time_t kDayS = 24 * 3600;

struct DayDose {
    time_t start = 0;  // gunun baslangici (yerel gece yarisi)
    float ml = NAN;    // o gunun doz toplami; olcum yoksa 0, doz bilinmiyorsa NAN
    int count = 0;     // olcum sayisi
};

// Gunluk doz toplamlari: out[i] = [todayStart - i gun, +1 gun) (i = 0 bugun, eskiye dogru).
// r zamana gore artan olmali. Gun 24 saat sayilir (yaz saati yok, UTC+3).
void dailyDoses(const Reading* r, int n, time_t todayStart, DayDose* out, int days);

// Son `days` x 24 saatin gunluk ortalama dozu (ml/gun). Veri pencerenin basindan
// 3 saatten gec basliyorsa kapsanan sureye boler; 12 saatten azsa ya da pencerede
// dozu bilinmeyen olcum varsa NAN.
float avgDailyDose(const Reading* r, int n, time_t now, int days);

// Giris hatasi metni ("User not found" / "Wrong password") -> kod.
enum class LoginError : uint8_t { None, UserNotFound, WrongPassword, Other };
LoginError classifyLoginError(const char* body);

}  // namespace aw
}  // namespace mixn
