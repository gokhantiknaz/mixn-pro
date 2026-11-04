#include "ui/ui.h"

#include <Arduino.h>
#include <stdio.h>

#include "hal/buzzer.h"
#include "hal/display.h"
#include "hal/power.h"
#include "model/parameter.h"
#include "services/settings.h"
#include "services/stir.h"
#include "services/test_store.h"
#include "services/time_service.h"
#include "ui/theme.h"

namespace ui {

// Ekran kuruculari (ayri .cpp dosyalarinda).
lv_obj_t* buildHome();
lv_obj_t* buildNewTest();
lv_obj_t* buildHistory();
lv_obj_t* buildGraph();
lv_obj_t* buildSettings();
lv_obj_t* buildStir();
lv_obj_t* buildLanguage();

namespace {
mixn::TestStore* g_store = nullptr;
mixn::Settings* g_settings = nullptr;
mixn::StirController* g_stir = nullptr;
mixn::TimeService* g_time = nullptr;
ScreenId g_current = ScreenId::Home;
ScreenId g_backTarget = ScreenId::Home;
lv_obj_t* g_clockLabel = nullptr;
lv_obj_t* g_stirIcon = nullptr;
lv_obj_t* g_batLabel = nullptr;
uint32_t g_lastClockMs = 0;
uint32_t g_lastBatMs = 0;
bool g_batLow = false;

// Ekran uykusu: 10 dk dokunma/tus hareketi olmazsa arka isik kapanir,
// herhangi bir dokunuşta (LVGL'in kendi aktivite sayacina gore) geri acilir.
constexpr uint32_t kSleepMs = 10 * 60 * 1000;
bool g_screenAsleep = false;

lv_obj_t* buildById(ScreenId id) {
    switch (id) {
        case ScreenId::NewTest:  return buildNewTest();
        case ScreenId::History:  return buildHistory();
        case ScreenId::Graph:    return buildGraph();
        case ScreenId::Settings: return buildSettings();
        case ScreenId::Stir:     return buildStir();
        case ScreenId::Language: return buildLanguage();
        case ScreenId::Home:
        default:                 return buildHome();
    }
}

void backEventCb(lv_event_t*) { open(g_backTarget); }

const char* batterySymbol(uint8_t pct) {
    if (pct >= 80) return LV_SYMBOL_BATTERY_FULL;
    if (pct >= 55) return LV_SYMBOL_BATTERY_3;
    if (pct >= 30) return LV_SYMBOL_BATTERY_2;
    if (pct >= 12) return LV_SYMBOL_BATTERY_1;
    return LV_SYMBOL_BATTERY_EMPTY;
}

void refreshHeader() {
    if (g_clockLabel) {
        char buf[16];
        if (g_time && g_time->isSet() && formatTs(g_time->now(), buf, sizeof(buf), 0)) {
            lv_label_set_text(g_clockLabel, buf);
        } else {
            uint32_t s = millis() / 1000;  // saat ayarli degil: calisma suresi
            lv_label_set_text_fmt(g_clockLabel, "%02u:%02u", (s / 60) % 100, s % 60);
        }
    }
    if (g_batLabel) {
        if (hal::batteryValid()) {
            uint8_t pct = hal::batteryPercent();
            char p[12];
            formatPercent(pct, p, sizeof(p));
            lv_label_set_text_fmt(g_batLabel, "%s %s",
                                  hal::batteryCharging() ? LV_SYMBOL_CHARGE : batterySymbol(pct),
                                  p);
            lv_obj_set_style_text_color(
                g_batLabel, lv_color_hex(g_batLow ? kColHigh : kColMuted), 0);
        } else {
            lv_label_set_text(g_batLabel, LV_SYMBOL_USB);
            lv_obj_set_style_text_color(g_batLabel, lv_color_hex(kColMuted), 0);
        }
    }
    if (g_stirIcon && g_stir) {
        if (g_stir->isSpinning()) {
            char p[12];
            formatPercent(g_stir->speed(), p, sizeof(p));
            lv_label_set_text_fmt(g_stirIcon, LV_SYMBOL_LOOP " %s", p);
            lv_obj_set_style_text_color(g_stirIcon, lv_color_hex(kColAccent2), 0);
            lv_obj_clear_flag(g_stirIcon, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(g_stirIcon, LV_OBJ_FLAG_HIDDEN);
        }
    }
}
}  // namespace

void init(mixn::TestStore* store, mixn::Settings* settings,
          mixn::StirController* stir, mixn::TimeService* time) {
    g_store = store;
    g_settings = settings;
    g_stir = stir;
    g_time = time;
    i18n::setLang(i18n::langFromIndex(settings->language(static_cast<uint8_t>(i18n::defaultLang()))));
    themeInit();
    // Ilk acilis: dil hic secilmediyse once dil secici.
    open(settings->languageChosen() ? ScreenId::Home : ScreenId::Language);
}

void applyLanguage(i18n::Lang l) {
    i18n::setLang(l);
    if (g_settings) g_settings->setLanguage(static_cast<uint8_t>(l));
}

void tick() {
    uint32_t now = millis();

    if (now - g_lastBatMs >= 4000) {
        g_lastBatMs = now;
        const bool wasLow = g_batLow;
        g_batLow = hal::batteryLow();
        if (g_stir) g_stir->setLocked(g_batLow);
        if (g_batLow && !wasLow) hal::buzzerBeep(500, 220);  // dusuk pile gecis - bir kez
    }
    if (now - g_lastClockMs >= 500) {
        g_lastClockMs = now;
        refreshHeader();
    }

    const uint32_t idleMs = lv_display_get_inactive_time(nullptr);
    if (!g_screenAsleep && idleMs >= kSleepMs) {
        g_screenAsleep = true;
        hal::setBacklight(0);
    } else if (g_screenAsleep && idleMs < kSleepMs) {
        g_screenAsleep = false;
        hal::setBacklight(g_settings ? g_settings->brightness() : 80);
    }
}

void open(ScreenId id) {
    g_current = id;
    lv_obj_t* scr = buildById(id);
    lv_screen_load_anim(scr, LV_SCR_LOAD_ANIM_FADE_IN, 180, 0, /*auto_del=*/true);
}

void back() { open(ScreenId::Home); }

mixn::TestStore& store() { return *g_store; }
mixn::Settings& settings() { return *g_settings; }
mixn::StirController& stir() { return *g_stir; }
mixn::TimeService& timeService() { return *g_time; }

time_t nowTs() { return (g_time && g_time->isSet()) ? g_time->now() : 0; }

int displayValue(mixn::ParamType t, float value, char* out, int cap) {
    const int n = mixn::formatValue(t, value, out, cap);
    i18n::localizeNumber(out);
    return n;
}

bool formatTs(time_t ts, char* out, int cap, int kind) {
    if (ts <= 0 || !out || cap <= 0) return false;
    struct tm t;
    localtime_r(&ts, &t);
    return strftime(out, cap, i18n::dateFormat(kind), &t) > 0;
}

void formatPercent(int v, char* out, int cap) {
    snprintf(out, cap, tr(Str::PERCENT_FMT), v);
}

const char* displayUnit(mixn::ParamType t) {
    return mixn::unitLabel(mixn::paramInfo(t).unit);
}

lv_obj_t* makeScreen(const char* title, bool showBack, ScreenId backTo) {
    g_backTarget = backTo;
    lv_obj_t* scr = lv_obj_create(nullptr);
    lv_obj_set_style_bg_color(scr, lv_color_hex(kColBg), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

    // ---- ust bar ----
    lv_obj_t* hdr = lv_obj_create(scr);
    lv_obj_set_size(hdr, lv_display_get_horizontal_resolution(nullptr), 34);
    lv_obj_set_pos(hdr, 0, 0);
    lv_obj_set_style_bg_color(hdr, lv_color_hex(kColHeader), 0);
    lv_obj_set_style_bg_opa(hdr, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(hdr, 0, 0);
    lv_obj_set_style_border_width(hdr, 0, 0);
    lv_obj_set_style_pad_left(hdr, showBack ? 2 : 10, 0);
    lv_obj_set_style_pad_right(hdr, 6, 0);
    lv_obj_set_style_pad_ver(hdr, 0, 0);
    lv_obj_set_style_pad_column(hdr, 4, 0);
    lv_obj_remove_flag(hdr, LV_OBJ_FLAG_SCROLLABLE);
    // [geri] [baslik - kalan genislik, sigmazsa "..."] [karistirici pil saat]
    lv_obj_set_flex_flow(hdr, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(hdr, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);

    if (showBack) {
        lv_obj_t* b = lv_button_create(hdr);
        lv_obj_set_size(b, 30, 30);
        lv_obj_set_style_bg_opa(b, LV_OPA_TRANSP, 0);
        lv_obj_set_style_shadow_width(b, 0, 0);
        lv_obj_set_style_pad_all(b, 0, 0);
        lv_obj_t* bl = lv_label_create(b);
        lv_label_set_text(bl, LV_SYMBOL_LEFT);
        lv_obj_set_style_text_color(bl, lv_color_hex(kColAccent2), 0);
        lv_obj_center(bl);
        lv_obj_add_event_cb(b, backEventCb, LV_EVENT_CLICKED, nullptr);
    }

    lv_obj_t* t = lv_label_create(hdr);
    lv_label_set_text(t, title);
    lv_obj_set_style_text_color(t, lv_color_hex(kColText), 0);
    lv_obj_set_style_text_font(t, &mixn_font_16, 0);
    lv_label_set_long_mode(t, LV_LABEL_LONG_DOT);
    lv_obj_set_width(t, 0);
    lv_obj_set_flex_grow(t, 1);

    // sag kume: [karistirici] [pil] [saat] - gizlenenler daralir
    lv_obj_t* rt = lv_obj_create(hdr);
    lv_obj_set_size(rt, LV_SIZE_CONTENT, 34);
    lv_obj_set_style_bg_opa(rt, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(rt, 0, 0);
    lv_obj_set_style_pad_all(rt, 0, 0);
    lv_obj_remove_flag(rt, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(rt, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(rt, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(rt, 7, 0);

    g_stirIcon = lv_label_create(rt);
    lv_obj_set_style_text_font(g_stirIcon, &mixn_font_14, 0);
    lv_obj_add_flag(g_stirIcon, LV_OBJ_FLAG_HIDDEN);

    g_batLabel = lv_label_create(rt);
    lv_obj_set_style_text_color(g_batLabel, lv_color_hex(kColMuted), 0);
    lv_obj_set_style_text_font(g_batLabel, &mixn_font_14, 0);

    g_clockLabel = lv_label_create(rt);
    lv_obj_set_style_text_color(g_clockLabel, lv_color_hex(kColMuted), 0);
    lv_obj_set_style_text_font(g_clockLabel, &mixn_font_14, 0);

    refreshHeader();

    // ---- icerik ----
    lv_obj_t* content = lv_obj_create(scr);
    lv_obj_set_size(content, lv_display_get_horizontal_resolution(nullptr),
                    lv_display_get_vertical_resolution(nullptr) - 34);
    lv_obj_set_pos(content, 0, 34);
    lv_obj_set_style_bg_opa(content, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(content, 0, 0);
    lv_obj_set_style_radius(content, 0, 0);
    lv_obj_set_style_pad_all(content, 12, 0);
    lv_obj_remove_flag(content, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(content, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(content, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(content, 8, 0);
    return content;
}

}  // namespace ui
