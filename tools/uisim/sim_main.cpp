// uisim: arayuzu PC'de (native) calistirip her ekranin 320x480 PNG goruntusunu alir.
// Kart gerekmez; yerlesim/tasma kontrolu ve tasarim onizlemesi icin.
//   pio run -e uisim && .pio/build/uisim/program.exe <cikis_klasoru>
//   .pio/build/uisim/program.exe --live   -> pencerede canli demo (fare = dokunmatik)
// Donanim (hal/) taklit edilir; servisler gercek kod, NVS/LittleFS bellekte.
#include <lvgl.h>
#include <stdint.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>

#include <string>
#include <vector>

#include "Arduino.h"
#include "LittleFS.h"
#include "i18n/i18n.h"
#include "model/parameter.h"
#include "services/settings.h"
#include "services/stir.h"
#include "services/test_store.h"
#include "services/time_service.h"
#include "live_win.h"
#include "net/net.h"
#include "ui/ui.h"

// ---- Arduino / hal taklitleri ----
static uint32_t g_ms = 0;
static bool g_live = false;  // --live: gercek zaman, pencere
static uint32_t g_liveStart = 0;
uint32_t millis() { return g_live ? liveNowMs() - g_liveStart : g_ms; }
void delay(uint32_t ms) {
    if (g_live)
        liveSleep(ms);
    else
        g_ms += ms;
}
SimSerial Serial;
SimLittleFS LittleFS;
extern "C" int settimeofday(const struct timeval*, const void*) { return 0; }

namespace hal {
void setBacklight(uint8_t) {}
void buzzerInit() {}
void buzzerBeep(uint16_t hz, uint16_t ms) {
    if (g_live) printf("[bip] %u Hz %u ms\n", hz, ms);
}
void motorInit() {}
void motorSetRaw(uint8_t v) {
    static int last = -1;
    if (g_live && v != last) printf("[motor] PWM %u/255\n", v);
    last = v;
}
bool rtcInit() { return false; }
bool rtcPresent() { return false; }
time_t rtcNow() { return 0; }
void rtcSet(time_t) {}
bool rtcLostPower() { return false; }
}  // namespace hal

namespace ui {
void debugOpenEntry(int paramIndex);
void debugOpenNumpad();
void debugOpenHistoryDetail(uint32_t id);
void debugOpenTimeSet();
void debugOpenSleep();
void debugOpenDosePicker(int paramIndex);
}  // namespace ui

// sim_net.cpp senaryo kontrolu
void simAwConfigure(bool on);
void simAwLatest(float kh, float ph);
void simAwState(net::AwState s, int http, mixn::aw::LoginError e);

// ---- ekran ----
constexpr int kW = 320;
constexpr int kH = 480;
static uint16_t g_fb[kW * kH];
static lv_color_t g_buf[kW * 60];

static uint32_t tickCb() { return millis(); }
static bool g_dirty = false;

static void flushCb(lv_display_t* d, const lv_area_t* a, uint8_t* px) {
    const uint16_t* src = reinterpret_cast<const uint16_t*>(px);
    const int w = lv_area_get_width(a);
    for (int y = a->y1; y <= a->y2; ++y) {
        memcpy(&g_fb[y * kW + a->x1], src, w * 2);
        src += w;
    }
    if (lv_display_flush_is_last(d)) g_dirty = true;
    lv_display_flush_ready(d);
}

// ---- en kucuk PNG yazici (sikistirmasiz deflate) ----
static uint32_t crc32(const uint8_t* p, size_t n, uint32_t c = 0xFFFFFFFFu) {
    for (size_t i = 0; i < n; ++i) {
        c ^= p[i];
        for (int k = 0; k < 8; ++k) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return c;
}
static void be32(std::vector<uint8_t>& v, uint32_t x) {
    for (int s = 24; s >= 0; s -= 8) v.push_back(static_cast<uint8_t>(x >> s));
}
static void chunk(FILE* f, const char* type, const std::vector<uint8_t>& data) {
    std::vector<uint8_t> v;
    be32(v, static_cast<uint32_t>(data.size()));
    v.insert(v.end(), type, type + 4);
    v.insert(v.end(), data.begin(), data.end());
    const uint32_t c = crc32(v.data() + 4, v.size() - 4) ^ 0xFFFFFFFFu;
    be32(v, c);
    fwrite(v.data(), 1, v.size(), f);
}
static void savePng(const std::string& path) {
    std::vector<uint8_t> raw;
    raw.reserve((kW * 3 + 1) * kH);
    for (int y = 0; y < kH; ++y) {
        raw.push_back(0);
        for (int x = 0; x < kW; ++x) {
            const uint16_t p = g_fb[y * kW + x];
            raw.push_back(static_cast<uint8_t>(((p >> 11) & 0x1F) * 255 / 31));
            raw.push_back(static_cast<uint8_t>(((p >> 5) & 0x3F) * 255 / 63));
            raw.push_back(static_cast<uint8_t>((p & 0x1F) * 255 / 31));
        }
    }
    std::vector<uint8_t> z = {0x78, 0x01};
    uint32_t a = 1, b = 0;
    for (uint8_t c : raw) {
        a = (a + c) % 65521;
        b = (b + a) % 65521;
    }
    for (size_t off = 0; off < raw.size(); off += 65535) {
        const size_t n = std::min<size_t>(65535, raw.size() - off);
        z.push_back(off + n >= raw.size() ? 1 : 0);
        z.push_back(n & 0xFF);
        z.push_back(n >> 8);
        z.push_back(~n & 0xFF);
        z.push_back((~n >> 8) & 0xFF);
        z.insert(z.end(), raw.begin() + off, raw.begin() + off + n);
    }
    be32(z, (b << 16) | a);

    FILE* f = fopen(path.c_str(), "wb");
    if (!f) {
        printf("[uisim] yazilamadi: %s\n", path.c_str());
        return;
    }
    static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    fwrite(sig, 1, 8, f);
    std::vector<uint8_t> ihdr;
    be32(ihdr, kW);
    be32(ihdr, kH);
    ihdr.insert(ihdr.end(), {8, 2, 0, 0, 0});
    chunk(f, "IHDR", ihdr);
    chunk(f, "IDAT", z);
    chunk(f, "IEND", {});
    fclose(f);
}

// ---- senaryo ----
static mixn::TestStore g_store;
static mixn::Settings g_settings;
static mixn::StirController g_stir;
static mixn::TimeService g_time;
static std::string g_out = ".";

static void run(uint32_t ms) {
    for (uint32_t t = 0; t < ms; t += 10) {
        g_ms += 10;
        g_stir.tick(g_ms);
        lv_timer_handler();
        ui::tick();
    }
}

static void shot(const char* name, uint32_t settleMs = 400) {
    run(settleMs);
    lv_refr_now(nullptr);
    savePng(g_out + "/" + name + ".png");
    lv_mem_monitor_t mon;
    lv_mem_monitor(&mon);
    printf("[uisim] %-24s LVGL bellek %u/%u KB kullanimda (en fazla %u KB)\n", name,
           static_cast<unsigned>((mon.total_size - mon.free_size) / 1024),
           static_cast<unsigned>(mon.total_size / 1024),
           static_cast<unsigned>(mon.max_used / 1024));
}

static void seed() {
    using P = mixn::ParamType;
    const time_t now = time(nullptr);
    const int d = 86400;
    struct S {
        P t;
        float v;
        int daysAgo;
    } recs[] = {
        {P::KH, 7.6f, 12}, {P::KH, 8.1f, 9}, {P::CA, 400.0f, 9}, {P::MG, 1320.0f, 14},
        {P::KH, 8.9f, 6},  {P::PO4, 0.14f, 6}, {P::KH, 8.5f, 3}, {P::CA, 412.0f, 3},
        {P::NO3, 6.5f, 3}, {P::PO4, 0.09f, 3}, {P::KH, 7.9f, 1}, {P::KH, 7.4f, 0},
        {P::PO4, 0.05f, 0}, {P::CA, 405.0f, 0},
    };
    for (const S& r : recs) g_store.add(r.t, r.v, now - r.daysAgo * d);
    g_settings.setTankLiters(300);
    g_settings.setDoseProduct(P::KH, 0);
    g_settings.setDoseProduct(P::CA, 5);
}

static void screens(const char* sfx) {
    char n[48];
    auto name = [&](const char* base) {
        snprintf(n, sizeof(n), "%s%s", base, sfx);
        return n;
    };
    ui::open(ui::ScreenId::Home);           shot(name("03_home"));
    ui::open(ui::ScreenId::NewTest);        shot(name("04_new_test"));
    ui::debugOpenEntry(0);                  shot(name("05_entry_kh"));
    ui::debugOpenEntry(2);                  shot(name("06_entry_mg"));
    ui::debugOpenNumpad();                  shot(name("07_numpad"));
    ui::open(ui::ScreenId::History);        shot(name("08_history"));
    ui::debugOpenHistoryDetail(12);         shot(name("09_history_detail"));
    ui::openGraphFor(mixn::ParamType::KH);  shot(name("10_graph"));
    ui::open(ui::ScreenId::Settings);       shot(name("11_settings"));
    ui::debugOpenSleep();                   shot(name("11b_sleep"));
    ui::debugOpenTimeSet();                 shot(name("12_time_set"));
    g_stir.setSpeed(65);
    g_stir.startTimed(mixn::StirController::kQuickRunMs);
    ui::open(ui::ScreenId::Stir);           shot(name("13_stir"), 3000);
    g_stir.setOn(false);
    ui::open(ui::ScreenId::Dose);           shot(name("14_dose"));
    ui::open(ui::ScreenId::DoseParam);      shot(name("15_dose_param"));
    ui::debugOpenDosePicker(0);             shot(name("16_dose_picker"));

    // ---- AquaWiz / WiFi ----
    using net::AwState;
    using mixn::aw::LoginError;
    ui::open(ui::ScreenId::AquaWiz);        shot(name("17_aquawiz"));
    ui::open(ui::ScreenId::AwDose);         shot(name("17e_aw_dose"));
    simAwLatest(6.4f, 8.52f);  // olcek disi KH (dugme uca yapisir), yuksek pH
    ui::open(ui::ScreenId::AquaWiz);        shot(name("17c_aquawiz_out"));
    simAwLatest(NAN, NAN);     // henuz olcum yok
    ui::open(ui::ScreenId::AquaWiz);        shot(name("17d_aquawiz_empty"));
    simAwConfigure(true);
    ui::open(ui::ScreenId::AwSetup);        shot(name("18_aw_setup"));
    ui::open(ui::ScreenId::Wifi);           shot(name("19_wifi"), 1800);
    {
        char t[64];
        snprintf(t, sizeof(t), i18n::tr(i18n::Str::WIFI_PASS_FMT), "EvAgi");
        ui::openTextInput(t, "", true, 64, nullptr);
        shot(name("20_text_input"));
    }
    simAwState(AwState::LoginFailed, 400, LoginError::WrongPassword);
    ui::open(ui::ScreenId::AwSetup);        shot(name("21_aw_login_failed"));
    simAwState(AwState::AuthRejected, 401, LoginError::None);
    ui::open(ui::ScreenId::Home);           shot(name("22_home_aw_rejected"));
    simAwConfigure(false);
    ui::open(ui::ScreenId::AquaWiz);        shot(name("23_aw_not_set"));
    ui::open(ui::ScreenId::AwSetup);        shot(name("24_aw_setup_empty"));
    ui::open(ui::ScreenId::Home);           shot(name("25_home_no_aw"));
    simAwConfigure(true);
}

// ---- canli demo ----
static LiveInput g_in;

static void liveReadCb(lv_indev_t*, lv_indev_data_t* data) {
    data->point.x = g_in.x;
    data->point.y = g_in.y;
    data->state = g_in.pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static int runLive() {
#ifdef _WIN32
    if (!liveOpen(kW, kH, g_fb)) {
        printf("[uisim] pencere acilamadi\n");
        return 1;
    }
    lv_indev_t* ind = lv_indev_create();  // ui::init kaydirma-geri icin indev'i arar
    lv_indev_set_type(ind, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(ind, liveReadCb);

    g_settings.begin();
    g_store.begin();
    g_stir.begin();
    g_time.begin();
    net::wifiBegin();
    net::awBegin();
    seed();
    ui::init(&g_store, &g_settings, &g_stir, &g_time);
    printf("[uisim] canli demo: fare = dokunmatik, S = ekran goruntusu, 1/2 = boyut, Esc = cik\n");
    printf("[uisim] ayarlar/kayitlar bellekte; her acilista ornek kayitlarla sifirdan baslar\n");

    int shotNo = 0;
    while (livePump(g_in)) {
        if (g_in.screenshot) {
            char n[32];
            snprintf(n, sizeof(n), "live_%02d.png", ++shotNo);
            savePng(g_out + "/" + n);
            printf("[uisim] kaydedildi: %s/%s\n", g_out.c_str(), n);
        }
        const uint32_t now = millis();
        g_stir.tick(now);
        g_time.tick(now);
        lv_timer_handler();
        ui::tick();
        if (g_dirty) {
            g_dirty = false;
            livePresent();
        }
        liveSleep(5);
    }
    return 0;
#else
    printf("[uisim] --live sadece Windows'ta\n");
    return 1;
#endif
}

int main(int argc, char** argv) {
    const bool live = argc > 1 && strcmp(argv[1], "--live") == 0;
    if (live) {
        g_live = true;
        g_liveStart = liveNowMs();
        if (argc > 2) g_out = argv[2];
    } else if (argc > 1) {
        g_out = argv[1];
    }

    lv_init();
    lv_tick_set_cb(tickCb);
    lv_display_t* disp = lv_display_create(kW, kH);
    lv_display_set_flush_cb(disp, flushCb);
    lv_display_set_buffers(disp, g_buf, nullptr, sizeof(g_buf), LV_DISPLAY_RENDER_MODE_PARTIAL);
    if (live) return runLive();

    g_settings.begin();
    g_store.begin();
    g_stir.begin();
    g_time.begin();
    net::wifiBegin();
    net::awBegin();
    seed();

    ui::init(&g_store, &g_settings, &g_stir, &g_time);
    shot("01_splash", 1200);
    run(2000);  // dil secilmedi -> dil secici
    shot("02_language");

    ui::applyLanguage(i18n::Lang::TR);
    screens("");
    ui::applyLanguage(i18n::Lang::DE);
    screens("_de");
    ui::applyLanguage(i18n::Lang::EN);
    ui::open(ui::ScreenId::Home);
    shot("03_home_en");
    printf("[uisim] bitti -> %s\n", g_out.c_str());
    return 0;
}
