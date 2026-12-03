#include <lvgl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "hal/display.h"
#include "model/parameter.h"
#include "net/net.h"
#include "services/settings.h"
#include "services/test_store.h"
#include "services/time_service.h"
#include "ui/theme.h"
#include "ui/ui.h"

namespace ui {

using mixn::ParamInfo;
using mixn::ParamType;

namespace {

lv_obj_t* g_brightVal = nullptr;
lv_obj_t* g_confirm = nullptr;

// Kart kabu: dikey ya da yatay dizilecek icerik konteyneri.
lv_obj_t* card(lv_obj_t* parent, bool rowFlow) {
    lv_obj_t* o = lv_obj_create(parent);
    lv_obj_set_width(o, lv_pct(100));
    lv_obj_set_height(o, LV_SIZE_CONTENT);
    styleCard(o);
    lv_obj_set_style_pad_ver(o, 6, 0);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(o, rowFlow ? LV_FLEX_FLOW_ROW : LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(o, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(o, 6, 0);
    return o;
}

lv_obj_t* title(lv_obj_t* parent, const char* txt) {
    lv_obj_t* l = lv_label_create(parent);
    lv_label_set_text(l, txt);
    lv_obj_set_style_text_color(l, lv_color_hex(kColText), 0);
    lv_obj_set_style_text_font(l, &mixn_font_16, 0);
    return l;
}

lv_obj_t* navButton(lv_obj_t* parent, const char* txt, lv_event_cb_t cb,
                    uint32_t textColor) {
    lv_obj_t* btn = lv_button_create(parent);
    lv_obj_set_width(btn, lv_pct(100));
    lv_obj_set_height(btn, 34);
    styleActionButton(btn, kColSurface);
    lv_obj_set_style_text_color(btn, lv_color_hex(textColor), 0);
    lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, nullptr);
    lv_obj_t* l = lv_label_create(btn);
    lv_label_set_text(l, txt);
    lv_obj_center(l);
    return btn;
}

// ---- parlaklik ----

void brightCb(lv_event_t* e) {
    auto* sl = static_cast<lv_obj_t*>(lv_event_get_target(e));
    int v = lv_slider_get_value(sl);
    settings().setBrightness(static_cast<uint8_t>(v));
    hal::setBacklight(static_cast<uint8_t>(v));
    if (g_brightVal) {
        char pct[12];
        formatPercent(v, pct, sizeof(pct));
        lv_label_set_text(g_brightVal, pct);
    }
}

// ---- verileri sil ----

void confirmClose() {
    if (g_confirm) {
        lv_obj_delete(g_confirm);
        g_confirm = nullptr;
    }
}
void wipeYesCb(lv_event_t*) {
    store().clear();
    confirmClose();
    open(ScreenId::Settings);
}
void wipeNoCb(lv_event_t*) { confirmClose(); }

void wipeAskCb(lv_event_t*) {
    g_confirm = lv_obj_create(lv_screen_active());
    lv_obj_set_size(g_confirm, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(g_confirm, lv_color_hex(kColBg), 0);
    lv_obj_set_style_bg_opa(g_confirm, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(g_confirm, 0, 0);
    lv_obj_set_style_radius(g_confirm, 0, 0);
    lv_obj_set_style_pad_all(g_confirm, 16, 0);
    lv_obj_remove_flag(g_confirm, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(g_confirm, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(g_confirm, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(g_confirm, 12, 0);
    lv_obj_move_foreground(g_confirm);

    lv_obj_t* q = lv_label_create(g_confirm);
    lv_label_set_text(q, tr(Str::WIPE_ASK));
    lv_obj_set_style_text_align(q, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(q, lv_color_hex(kColText), 0);
    lv_obj_set_style_text_font(q, &mixn_font_18, 0);

    lv_obj_t* n = lv_label_create(g_confirm);
    lv_label_set_text_fmt(n, tr(Str::RECORDS_FMT), static_cast<unsigned>(store().count()));
    lv_obj_set_style_text_color(n, lv_color_hex(kColMuted), 0);

    lv_obj_t* actions = lv_obj_create(g_confirm);
    lv_obj_set_size(actions, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(actions, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(actions, 0, 0);
    lv_obj_set_style_pad_all(actions, 0, 0);
    lv_obj_set_style_pad_column(actions, 8, 0);
    lv_obj_set_flex_flow(actions, LV_FLEX_FLOW_ROW);
    lv_obj_remove_flag(actions, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* no = lv_button_create(actions);
    lv_obj_set_height(no, 44);
    lv_obj_set_flex_grow(no, 1);
    styleActionButton(no, kColSurface2);
    lv_obj_add_event_cb(no, wipeNoCb, LV_EVENT_CLICKED, nullptr);
    lv_obj_center(lv_label_create(no));
    lv_label_set_text(lv_obj_get_child(no, 0), tr(Str::KEEP));

    lv_obj_t* yes = lv_button_create(actions);
    lv_obj_set_height(yes, 44);
    lv_obj_set_flex_grow(yes, 1);
    styleActionButton(yes, 0xB23A3A);
    lv_obj_add_event_cb(yes, wipeYesCb, LV_EVENT_CLICKED, nullptr);
    lv_obj_center(lv_label_create(yes));
    lv_label_set_text(lv_obj_get_child(yes, 0), tr(Str::DELETE));
}

// ---- saat & tarih ----

lv_obj_t* g_rYear = nullptr;
lv_obj_t* g_rMon = nullptr;
lv_obj_t* g_rDay = nullptr;
lv_obj_t* g_rHour = nullptr;
lv_obj_t* g_rMin = nullptr;

constexpr int kYearBase = 2025;

void fillRange(char* buf, int cap, int from, int to) {
    int n = 0;
    for (int v = from; v <= to && n < cap - 4; ++v)
        n += snprintf(buf + n, cap - n, (v == from ? "%02d" : "\n%02d"), v);
}

lv_obj_t* makeRoller(lv_obj_t* parent, const char* opts, int sel, int w) {
    lv_obj_t* r = lv_roller_create(parent);
    lv_roller_set_options(r, opts, LV_ROLLER_MODE_NORMAL);
    lv_roller_set_visible_row_count(r, 3);
    lv_obj_set_width(r, w);
    lv_roller_set_selected(r, sel < 0 ? 0 : sel, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(r, lv_color_hex(kColSurface), 0);
    lv_obj_set_style_border_width(r, 0, 0);
    lv_obj_set_style_text_font(r, &mixn_font_18, 0);
    lv_obj_set_style_bg_color(r, lv_color_hex(kColAccent), LV_PART_SELECTED);
    return r;
}

void timeSaveCb(lv_event_t*) {
    int y = kYearBase + lv_roller_get_selected(g_rYear);
    int mo = 1 + lv_roller_get_selected(g_rMon);
    int d = 1 + lv_roller_get_selected(g_rDay);
    int h = lv_roller_get_selected(g_rHour);
    int mi = lv_roller_get_selected(g_rMin);
    timeService().setDateTime(y, mo, d, h, mi);
    open(ScreenId::Settings);
}

void timeSetCb(lv_event_t*) {
    lv_obj_t* c = makeScreen(tr(Str::TIME_DATE_TITLE), /*showBack=*/true, ScreenId::Settings);
    lv_obj_set_flex_align(c, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(c, 12, 0);

    struct tm t = {};
    time_t base = timeService().isSet() ? timeService().now() : 0;
    if (base > 0) {
        localtime_r(&base, &t);
    } else {
        t.tm_year = 2026 - 1900;
        t.tm_mon = 0;
        t.tm_mday = 1;
        t.tm_hour = 12;
    }

    static char yb[64], mb[48], db[128], hb[96], nb[256];
    fillRange(yb, sizeof(yb), kYearBase, kYearBase + 10);
    fillRange(mb, sizeof(mb), 1, 12);
    fillRange(db, sizeof(db), 1, 31);
    fillRange(hb, sizeof(hb), 0, 23);
    fillRange(nb, sizeof(nb), 0, 59);

    lv_obj_t* dateRow = lv_obj_create(c);
    lv_obj_set_size(dateRow, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(dateRow, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(dateRow, 0, 0);
    lv_obj_set_style_pad_all(dateRow, 0, 0);
    lv_obj_remove_flag(dateRow, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(dateRow, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(dateRow, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(dateRow, 6, 0);
    g_rDay = makeRoller(dateRow, db, t.tm_mday - 1, 60);
    g_rMon = makeRoller(dateRow, mb, t.tm_mon, 60);
    g_rYear = makeRoller(dateRow, yb, (t.tm_year + 1900) - kYearBase, 84);

    lv_obj_t* timeRow = lv_obj_create(c);
    lv_obj_set_size(timeRow, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(timeRow, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(timeRow, 0, 0);
    lv_obj_set_style_pad_all(timeRow, 0, 0);
    lv_obj_remove_flag(timeRow, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(timeRow, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(timeRow, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(timeRow, 6, 0);
    g_rHour = makeRoller(timeRow, hb, t.tm_hour, 72);
    lv_obj_t* colon = lv_label_create(timeRow);
    lv_label_set_text(colon, ":");
    lv_obj_set_style_text_color(colon, lv_color_hex(kColText), 0);
    g_rMin = makeRoller(timeRow, nb, t.tm_min, 72);

    lv_obj_t* save = lv_button_create(c);
    lv_obj_set_width(save, lv_pct(100));
    lv_obj_set_height(save, 46);
    styleActionButton(save, kColAccent2);
    lv_obj_add_event_cb(save, timeSaveCb, LV_EVENT_CLICKED, nullptr);
    lv_obj_t* sl = lv_label_create(save);
    lv_label_set_text(sl, tr(Str::SAVE));
    lv_obj_center(sl);

    lv_screen_load_anim(lv_obj_get_parent(c), LV_SCR_LOAD_ANIM_FADE_IN, 150, 0, true);
}

// ---- hakkinda ----

void aboutCb(lv_event_t*) {
    lv_obj_t* c = makeScreen(tr(Str::ABOUT), /*showBack=*/true, ScreenId::Settings);
    lv_obj_set_flex_align(c, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(c, 6, 0);

    lv_obj_t* name = lv_label_create(c);
    lv_label_set_text(name, "MixN");
    lv_obj_set_style_text_font(name, &lv_font_montserrat_42, 0);
    lv_obj_set_style_text_color(name, lv_color_hex(kColText), 0);

    lv_obj_t* sub = lv_label_create(c);
    lv_label_set_text(sub, tr(Str::ABOUT_SUBTITLE));
    lv_obj_set_style_text_color(sub, lv_color_hex(kColMuted), 0);

    lv_obj_t* ver = lv_label_create(c);
    lv_label_set_text(ver, "v0.1.0");
    lv_obj_set_style_text_color(ver, lv_color_hex(kColAccent2), 0);
    lv_obj_set_style_text_font(ver, &mixn_font_16, 0);

    lv_obj_t* info = lv_label_create(c);
    lv_label_set_text_fmt(info, tr(Str::ABOUT_INFO_FMT),
                          static_cast<unsigned>(store().count()),
                          tr(store().persistent() ? Str::STORE_PERSISTENT : Str::STORE_RAM),
                          timeService().hasRtc() ? "BL8563" : tr(Str::RTC_NONE));
    lv_obj_set_style_text_align(info, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(info, lv_color_hex(kColMuted), 0);
    lv_obj_set_style_text_font(info, &mixn_font_14, 0);
    lv_obj_set_style_pad_top(info, 16, 0);

    lv_obj_t* cr = lv_label_create(c);
    lv_label_set_text(cr, "(c) 2026 MixN");
    lv_obj_set_style_text_color(cr, lv_color_hex(kColMuted), 0);
    lv_obj_set_style_text_font(cr, &mixn_font_14, 0);

    lv_screen_load_anim(lv_obj_get_parent(c), LV_SCR_LOAD_ANIM_FADE_IN, 150, 0, true);
}

// ---- ekran uykusu (Ultra U16, Pro P27) ----

lv_obj_t* g_sleepModal = nullptr;
constexpr uint16_t kSleepPresets[] = {1, 5, 10, 30, 60, 120, 480, 0};  // dk; 0 = hic

void formatSleep(uint16_t min, char* out, int cap) {
    if (min == 0)
        lv_snprintf(out, cap, "%s", tr(Str::SLEEP_NEVER));
    else if (min % 60 == 0)
        lv_snprintf(out, cap, tr(Str::SLEEP_H_FMT), min / 60);
    else
        lv_snprintf(out, cap, tr(Str::SLEEP_MIN_FMT), min);
}

void sleepClose() {
    if (g_sleepModal) lv_obj_delete(g_sleepModal);
}

void sleepPickCb(lv_event_t* e) {
    const auto min = static_cast<uint16_t>(reinterpret_cast<uintptr_t>(lv_event_get_user_data(e)));
    settings().setSleepMinutes(min);
    sleepClose();
    open(ScreenId::Settings);
}

void sleepCustomCb(lv_event_t*) {
    sleepClose();
    openNumpad(tr(Str::SLEEP_CUSTOM), /*allowDecimal=*/false, [](float v) {
        long m = lroundf(v);
        if (m < 0) m = 0;
        if (m > mixn::Settings::kMaxSleepMin) m = mixn::Settings::kMaxSleepMin;
        settings().setSleepMinutes(static_cast<uint16_t>(m));
        open(ScreenId::Settings);
    });
}

void sleepAwakeCb(lv_event_t* e) {
    auto* sw = static_cast<lv_obj_t*>(lv_event_get_target(e));
    settings().setAwKeepAwake(lv_obj_has_state(sw, LV_STATE_CHECKED));
}

lv_obj_t* sleepButton(lv_obj_t* parent, const char* txt, bool selected, lv_event_cb_t cb,
                      void* user) {
    lv_obj_t* b = lv_button_create(parent);
    lv_obj_set_size(b, 1, kRowH);
    lv_obj_set_flex_grow(b, 1);
    styleActionButton(b, selected ? kColPrimary : kColSurface);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, user);
    lv_obj_t* l = lv_label_create(b);
    lv_label_set_text(l, txt);
    lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
    lv_obj_set_style_max_width(l, lv_pct(100), 0);
    lv_obj_center(l);
    return b;
}

void sleepOpenCb(lv_event_t*) {
    sleepClose();
    g_sleepModal = lv_obj_create(lv_screen_active());
    lv_obj_t* m = g_sleepModal;
    lv_obj_set_size(m, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(m, lv_color_hex(kColBg), 0);
    lv_obj_set_style_bg_opa(m, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(m, 0, 0);
    lv_obj_set_style_radius(m, 0, 0);
    lv_obj_set_style_pad_all(m, 10, 0);
    lv_obj_set_style_pad_row(m, 8, 0);
    lv_obj_remove_flag(m, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(m, LV_FLEX_FLOW_COLUMN);
    lv_obj_add_event_cb(m, [](lv_event_t* e) {
        if (lv_event_get_target(e) == g_sleepModal) g_sleepModal = nullptr;
    }, LV_EVENT_DELETE, nullptr);

    // ust satir: baslik + kapat
    lv_obj_t* top = box(m, LV_FLEX_FLOW_ROW, 8);
    lv_obj_set_size(top, lv_pct(100), 36);
    lv_obj_set_flex_align(top, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_t* tl = lv_label_create(top);
    lv_label_set_text(tl, tr(Str::SLEEP));
    lv_obj_set_style_text_font(tl, fontH2(), 0);
    lv_obj_set_style_text_color(tl, lv_color_hex(kColText), 0);
    lv_obj_t* x = lv_button_create(top);
    lv_obj_set_size(x, LV_SIZE_CONTENT, 36);
    styleActionButton(x, kColSurface2);
    lv_obj_set_style_pad_hor(x, 14, 0);
    lv_obj_add_event_cb(x, [](lv_event_t*) { sleepClose(); }, LV_EVENT_CLICKED, nullptr);
    lv_obj_t* xl = lv_label_create(x);
    lv_label_set_text(xl, tr(Str::CANCEL));
    lv_obj_center(xl);

    // hazir sureler: 4 satir x 2 (320 px dikey)
    const uint16_t cur = settings().sleepMinutes();
    bool preset = false;
    char buf[48];
    for (int r = 0; r < 4; ++r) {
        lv_obj_t* row = box(m, LV_FLEX_FLOW_ROW, 8);
        lv_obj_set_width(row, lv_pct(100));
        for (int i = r * 2; i < r * 2 + 2; ++i) {
            const uint16_t v = kSleepPresets[i];
            formatSleep(v, buf, sizeof(buf));
            if (v == cur) preset = true;
            sleepButton(row, buf, v == cur, sleepPickCb,
                        reinterpret_cast<void*>(static_cast<uintptr_t>(v)));
        }
    }
    // serbest giris (dakika); secili deger hazirlarda yoksa burada gorunur
    if (preset) {
        lv_snprintf(buf, sizeof(buf), "%s", tr(Str::SLEEP_CUSTOM));
    } else {
        char v[24];
        formatSleep(cur, v, sizeof(v));
        lv_snprintf(buf, sizeof(buf), "%s: %s", tr(Str::SLEEP_CUSTOM), v);
    }
    lv_obj_t* crow = box(m, LV_FLEX_FLOW_ROW, 8);
    lv_obj_set_width(crow, lv_pct(100));
    sleepButton(crow, buf, !preset, sleepCustomCb, nullptr);

    // AquaWiz acikken uyuma
    lv_obj_t* aw = lv_obj_create(m);
    lv_obj_set_size(aw, lv_pct(100), LV_SIZE_CONTENT);
    styleCard(aw);
    lv_obj_set_style_pad_ver(aw, 10, 0);
    lv_obj_set_style_pad_column(aw, 10, 0);
    lv_obj_set_style_pad_hor(aw, 12, 0);
    lv_obj_remove_flag(aw, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(aw, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(aw, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_t* al = lv_label_create(aw);
    lv_label_set_text(al, tr(Str::SLEEP_AW_AWAKE));
    lv_label_set_long_mode(al, LV_LABEL_LONG_WRAP);  // 320 px'te iki satira inebilir
    lv_obj_set_width(al, 1);
    lv_obj_set_flex_grow(al, 1);
    lv_obj_set_style_text_color(al, lv_color_hex(kColText), 0);
    lv_obj_t* sw = lv_switch_create(aw);
    lv_obj_set_size(sw, 52, 28);
    lv_obj_set_style_bg_color(sw, lv_color_hex(kColAccent2), LV_PART_INDICATOR | LV_STATE_CHECKED);
    if (settings().awKeepAwake()) lv_obj_add_state(sw, LV_STATE_CHECKED);
    lv_obj_add_event_cb(sw, sleepAwakeCb, LV_EVENT_VALUE_CHANGED, nullptr);
}

// ---- dozaj (ayri ekran: screen_dose.cpp) ----

void doseCb(lv_event_t*) { open(ScreenId::Dose); }

// ---- dil ----

void languageCb(lv_event_t*) { open(ScreenId::Language); }

// ---- ag ----

void wifiCb(lv_event_t*) { open(ScreenId::Wifi); }
void awCb(lv_event_t*) { open(net::awConfigured() ? ScreenId::AwSetup : ScreenId::AquaWiz); }

// Tiklanabilir satir karti: solda baslik, sagda deger (renkli).
lv_obj_t* valueRow(lv_obj_t* parent, const char* name, const char* value, uint32_t col,
                   lv_event_cb_t cb) {
    lv_obj_t* box = card(parent, /*rowFlow=*/true);
    lv_obj_add_flag(box, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(box, cb, LV_EVENT_CLICKED, nullptr);
    title(box, name);
    lv_obj_t* val = lv_label_create(box);
    lv_label_set_text(val, value);
    lv_label_set_long_mode(val, LV_LABEL_LONG_DOT);
    lv_obj_set_style_max_width(val, 170, 0);
    lv_obj_set_style_text_color(val, lv_color_hex(col), 0);
    return box;
}

}  // namespace

void debugOpenTimeSet() { timeSetCb(nullptr); }
void debugOpenSleep() { sleepOpenCb(nullptr); }

lv_obj_t* buildSettings() {
    g_brightVal = nullptr;
    g_confirm = nullptr;
    g_sleepModal = nullptr;

    lv_obj_t* c = makeScreen(tr(Str::SETTINGS), /*showBack=*/true);
    lv_obj_set_flex_align(c, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(c, 5, 0);

    // --- parlaklik ---
    {
        lv_obj_t* box = card(c, /*rowFlow=*/false);

        lv_obj_t* head = lv_obj_create(box);
        lv_obj_set_width(head, lv_pct(100));
        lv_obj_set_height(head, LV_SIZE_CONTENT);
        lv_obj_set_style_bg_opa(head, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(head, 0, 0);
        lv_obj_set_style_pad_all(head, 0, 0);
        lv_obj_remove_flag(head, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_flex_flow(head, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(head, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER,
                              LV_FLEX_ALIGN_CENTER);
        title(head, tr(Str::BRIGHTNESS));
        g_brightVal = lv_label_create(head);
        char pct[12];
        formatPercent(settings().brightness(), pct, sizeof(pct));
        lv_label_set_text(g_brightVal, pct);
        lv_obj_set_style_text_color(g_brightVal, lv_color_hex(kColMuted), 0);

        lv_obj_t* sl = lv_slider_create(box);
        lv_obj_set_width(sl, lv_pct(100));
        lv_slider_set_range(sl, 10, 100);
        lv_slider_set_value(sl, settings().brightness(), LV_ANIM_OFF);
        lv_obj_set_style_bg_color(sl, lv_color_hex(kColAccent), LV_PART_INDICATOR);
        lv_obj_set_style_bg_color(sl, lv_color_hex(kColAccent2), LV_PART_KNOB);
        lv_obj_add_event_cb(sl, brightCb, LV_EVENT_VALUE_CHANGED, nullptr);
    }

    // --- saat & tarih (satirda sadece tarih; roller ekraninda ikisi de ayarlanir) ---
    {
        lv_obj_t* box = card(c, /*rowFlow=*/true);
        lv_obj_add_flag(box, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(box, timeSetCb, LV_EVENT_CLICKED, nullptr);
        title(box, tr(Str::DATE_TIME));

        char d[16];
        const bool set =
            formatTs(timeService().isSet() ? timeService().now() : 0, d, sizeof(d), 3);
        lv_obj_t* val = lv_label_create(box);
        lv_label_set_text(val, set ? d : tr(Str::SET_ACTION));
        lv_obj_set_style_text_color(val, lv_color_hex(kColMuted), 0);
    }

    // --- dil (satirda aktif dilin kendi adi) ---
    {
        lv_obj_t* box = card(c, /*rowFlow=*/true);
        lv_obj_add_flag(box, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(box, languageCb, LV_EVENT_CLICKED, nullptr);
        title(box, tr(Str::LANGUAGE));
        lv_obj_t* val = lv_label_create(box);
        lv_label_set_text(val, i18n::langName(i18n::lang()));
        lv_obj_set_style_text_color(val, lv_color_hex(kColMuted), 0);
    }

    // --- ekran uykusu ---
    {
        char v[24];
        formatSleep(settings().sleepMinutes(), v, sizeof(v));
        valueRow(c, tr(Str::SLEEP), v, kColMuted, sleepOpenCb);
    }

    // --- WiFi (bagli ag adi ya da durum) ---
    {
        char v[48];
        uint32_t col = kColMuted;
        const net::WifiState ws = net::wifiState();
        if (!net::wifiConfigured()) {
            lv_snprintf(v, sizeof(v), "%s", tr(Str::WIFI_OFF));
            col = kColFaint;
        } else if (ws == net::WifiState::Connected) {
            lv_snprintf(v, sizeof(v), LV_SYMBOL_WIFI " %s", net::wifiSsid());
        } else {
            lv_snprintf(v, sizeof(v), "%s", net::wifiSsid());
            col = kColLow;
        }
        lv_obj_t* r = valueRow(c, tr(Str::WIFI), v, col, wifiCb);
        if (ws == net::WifiState::Connected) {
            lv_obj_set_style_text_color(lv_obj_get_child(r, 1), lv_color_hex(kColText), 0);
        }
    }

    // --- AquaWiz (durum) ---
    {
        net::AwSnapshot s;
        net::awSnapshot(s);
        char v[64];
        const uint32_t col = awStatusText(s, v, sizeof(v));
        valueRow(c, tr(Str::AQUAWIZ), v, col, awCb);
    }

    // CST826 kapasitif: dokunmatik kalibrasyonu gerekmiyor, buton kaldirildi.
    navButton(c, tr(Str::DOSE_SETUP), doseCb, kColText);
    navButton(c, tr(Str::WIPE_DATA), wipeAskCb, kColHigh);
    navButton(c, tr(Str::ABOUT), aboutCb, kColText);

    return lv_obj_get_parent(c);
}

}  // namespace ui
