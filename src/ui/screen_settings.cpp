#include <lvgl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "hal/display.h"
#include "model/parameter.h"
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

// ---- dozaj kalibrasyonu ----

struct DoseBumpCtx {
    uint8_t idx;
    int8_t dir;
};

constexpr int kParamCount = static_cast<int>(ParamType::COUNT);
float g_doseTmp[kParamCount];
lv_obj_t* g_doseLabels[kParamCount] = {nullptr};
DoseBumpCtx g_doseBumpCtx[kParamCount * 2];

void doseRefreshRow(int i) {
    if (!g_doseLabels[i]) return;
    if (g_doseTmp[i] <= 0.0f) {
        lv_label_set_text(g_doseLabels[i], tr(Str::DOSE_OFF));
    } else {
        char v[16];
        snprintf(v, sizeof(v), "%.1f", static_cast<double>(g_doseTmp[i]));
        i18n::localizeNumber(v);
        lv_label_set_text_fmt(g_doseLabels[i], "%s %s", v, tr(Str::ML_PER_UNIT));
    }
}

void doseBumpCb(lv_event_t* e) {
    auto* ctx = static_cast<DoseBumpCtx*>(lv_event_get_user_data(e));
    float v = g_doseTmp[ctx->idx] + ctx->dir * 0.5f;
    if (v < 0.0f) v = 0.0f;
    if (v > 50.0f) v = 50.0f;
    g_doseTmp[ctx->idx] = v;
    doseRefreshRow(ctx->idx);
}

void doseSaveCb(lv_event_t*) {
    for (int i = 0; i < kParamCount; ++i) {
        settings().setDoseRatio(static_cast<ParamType>(i), g_doseTmp[i]);
    }
    open(ScreenId::Settings);
}

// ---- dozaj icin numpad (deger dogrudan yazilabilsin, sadece +/- degil) ----

char g_doseNp[12];
lv_obj_t* g_doseNpModal = nullptr;
lv_obj_t* g_doseNpLabel = nullptr;
int g_doseNpIdx = -1;

void doseNpClose() {
    if (g_doseNpModal) {
        lv_obj_delete(g_doseNpModal);
        g_doseNpModal = nullptr;
        g_doseNpLabel = nullptr;
    }
    g_doseNpIdx = -1;
}

void doseNpRefresh() {
    if (!g_doseNpLabel) return;
    char shown[sizeof(g_doseNp)];
    snprintf(shown, sizeof(shown), "%s", g_doseNp[0] ? g_doseNp : "0");
    i18n::localizeNumber(shown);
    lv_label_set_text(g_doseNpLabel, shown);
}

void doseNpKeyCb(lv_event_t* e) {
    auto* bm = static_cast<lv_obj_t*>(lv_event_get_target(e));
    uint32_t id = lv_buttonmatrix_get_selected_button(bm);
    const char* txt = lv_buttonmatrix_get_button_text(bm, id);
    if (!txt) return;

    size_t len = strlen(g_doseNp);
    if (strcmp(txt, LV_SYMBOL_BACKSPACE) == 0) {
        if (len > 0) g_doseNp[len - 1] = '\0';
    } else if (strcmp(txt, i18n::decimalSep()) == 0) {  // tampon hep '.'
        if (!strchr(g_doseNp, '.') && len > 0 && len < sizeof(g_doseNp) - 1) {
            g_doseNp[len] = '.';
            g_doseNp[len + 1] = '\0';
        }
    } else if (len < sizeof(g_doseNp) - 1) {
        g_doseNp[len] = txt[0];
        g_doseNp[len + 1] = '\0';
    }
    doseNpRefresh();
}

void doseNpOkCb(lv_event_t*) {
    if (g_doseNpIdx >= 0) {
        float v = g_doseNp[0] ? static_cast<float>(atof(g_doseNp)) : 0.0f;
        if (v < 0.0f) v = 0.0f;
        if (v > 50.0f) v = 50.0f;
        g_doseTmp[g_doseNpIdx] = v;
        doseRefreshRow(g_doseNpIdx);
    }
    doseNpClose();
}

void doseNpCancelCb(lv_event_t*) { doseNpClose(); }

void openDoseNumpad(int idx) {
    g_doseNpIdx = idx;
    g_doseNp[0] = '\0';

    g_doseNpModal = lv_obj_create(lv_screen_active());
    lv_obj_set_size(g_doseNpModal, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(g_doseNpModal, lv_color_hex(kColBg), 0);
    lv_obj_set_style_bg_opa(g_doseNpModal, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(g_doseNpModal, 0, 0);
    lv_obj_set_style_radius(g_doseNpModal, 0, 0);
    lv_obj_set_style_pad_all(g_doseNpModal, 10, 0);
    lv_obj_remove_flag(g_doseNpModal, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(g_doseNpModal, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(g_doseNpModal, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(g_doseNpModal, 8, 0);
    lv_obj_move_foreground(g_doseNpModal);

    const ParamInfo& p = mixn::paramInfo(static_cast<ParamType>(idx));
    lv_obj_t* ttl = lv_label_create(g_doseNpModal);
    lv_label_set_text_fmt(ttl, "%s - %s", p.code, tr(Str::ML_PER_UNIT));
    lv_obj_set_style_text_color(ttl, lv_color_hex(kColMuted), 0);

    g_doseNpLabel = lv_label_create(g_doseNpModal);
    lv_label_set_text(g_doseNpLabel, "0");
    lv_obj_set_style_text_font(g_doseNpLabel, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(g_doseNpLabel, lv_color_hex(kColText), 0);

    static const char* kMap[] = {"7", "8", "9", "\n",
                                 "4", "5", "6", "\n",
                                 "1", "2", "3", "\n",
                                 ".", "0", LV_SYMBOL_BACKSPACE, ""};
    kMap[12] = i18n::decimalSep();  // "," (tr/de) ya da "."
    lv_obj_t* bm = lv_buttonmatrix_create(g_doseNpModal);
    lv_buttonmatrix_set_map(bm, kMap);
    lv_obj_set_width(bm, lv_pct(100));
    lv_obj_set_flex_grow(bm, 1);
    lv_obj_set_style_bg_opa(bm, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(bm, 0, 0);
    lv_obj_set_style_pad_all(bm, 0, 0);
    lv_obj_set_style_pad_gap(bm, 6, 0);
    lv_obj_set_style_text_font(bm, &mixn_font_20, LV_PART_ITEMS);
    lv_obj_set_style_radius(bm, 8, LV_PART_ITEMS);
    lv_obj_set_style_bg_opa(bm, LV_OPA_COVER, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(bm, lv_color_hex(kColSurface2), LV_PART_ITEMS);
    lv_obj_set_style_text_color(bm, lv_color_hex(kColText), LV_PART_ITEMS);
    lv_obj_add_event_cb(bm, doseNpKeyCb, LV_EVENT_VALUE_CHANGED, nullptr);

    lv_obj_t* actions = lv_obj_create(g_doseNpModal);
    lv_obj_set_size(actions, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(actions, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(actions, 0, 0);
    lv_obj_set_style_pad_all(actions, 0, 0);
    lv_obj_set_flex_flow(actions, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(actions, 8, 0);
    lv_obj_remove_flag(actions, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* cancel = lv_button_create(actions);
    lv_obj_set_height(cancel, 44);
    lv_obj_set_flex_grow(cancel, 1);
    styleActionButton(cancel, kColSurface2);
    lv_obj_add_event_cb(cancel, doseNpCancelCb, LV_EVENT_CLICKED, nullptr);
    lv_obj_t* cl = lv_label_create(cancel);
    lv_label_set_text(cl, tr(Str::CANCEL));
    lv_obj_center(cl);

    lv_obj_t* ok = lv_button_create(actions);
    lv_obj_set_height(ok, 44);
    lv_obj_set_flex_grow(ok, 1);
    styleActionButton(ok, kColAccent2);
    lv_obj_add_event_cb(ok, doseNpOkCb, LV_EVENT_CLICKED, nullptr);
    lv_obj_t* ol = lv_label_create(ok);
    lv_label_set_text(ol, tr(Str::OK));
    lv_obj_center(ol);
}

void doseRowClickCb(lv_event_t* e) {
    int idx = static_cast<int>(reinterpret_cast<intptr_t>(lv_event_get_user_data(e)));
    openDoseNumpad(idx);
}

void doseCalibCb(lv_event_t*) {
    lv_obj_t* c = makeScreen(tr(Str::DOSE_CALIB_TITLE), /*showBack=*/true, ScreenId::Settings);
    lv_obj_set_flex_align(c, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(c, 4, 0);

    lv_obj_t* hint = lv_label_create(c);
    lv_label_set_text(hint, tr(Str::DOSE_CALIB_HINT));
    lv_obj_set_style_text_color(hint, lv_color_hex(kColMuted), 0);
    lv_obj_set_style_text_font(hint, &mixn_font_14, 0);

    for (int i = 0; i < kParamCount; ++i) {
        const auto type = static_cast<ParamType>(i);
        g_doseTmp[i] = settings().doseRatio(type);
        const ParamInfo& p = mixn::paramInfo(type);

        lv_obj_t* row = card(c, /*rowFlow=*/true);
        lv_obj_set_style_pad_ver(row, 4, 0);
        lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(row, doseRowClickCb, LV_EVENT_CLICKED,
                            reinterpret_cast<void*>(static_cast<intptr_t>(i)));

        lv_obj_t* code = lv_label_create(row);
        lv_label_set_text(code, p.code);
        lv_obj_set_style_text_color(code, lv_color_hex(kColText), 0);
        lv_obj_set_style_text_font(code, &mixn_font_16, 0);

        lv_obj_t* minus = lv_button_create(row);
        lv_obj_set_size(minus, 28, 28);
        styleActionButton(minus, kColSurface2);
        g_doseBumpCtx[i * 2] = DoseBumpCtx{static_cast<uint8_t>(i), -1};
        lv_obj_add_event_cb(minus, doseBumpCb, LV_EVENT_CLICKED, &g_doseBumpCtx[i * 2]);
        lv_obj_add_event_cb(minus, doseBumpCb, LV_EVENT_LONG_PRESSED_REPEAT,
                            &g_doseBumpCtx[i * 2]);
        lv_obj_t* ml = lv_label_create(minus);
        lv_label_set_text(ml, "-");
        lv_obj_center(ml);

        g_doseLabels[i] = lv_label_create(row);
        lv_obj_set_style_text_color(g_doseLabels[i], lv_color_hex(kColMuted), 0);
        lv_obj_set_width(g_doseLabels[i], 130);
        lv_label_set_long_mode(g_doseLabels[i], LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_align(g_doseLabels[i], LV_TEXT_ALIGN_CENTER, 0);
        doseRefreshRow(i);

        lv_obj_t* plus = lv_button_create(row);
        lv_obj_set_size(plus, 28, 28);
        styleActionButton(plus, kColSurface2);
        g_doseBumpCtx[i * 2 + 1] = DoseBumpCtx{static_cast<uint8_t>(i), 1};
        lv_obj_add_event_cb(plus, doseBumpCb, LV_EVENT_CLICKED, &g_doseBumpCtx[i * 2 + 1]);
        lv_obj_add_event_cb(plus, doseBumpCb, LV_EVENT_LONG_PRESSED_REPEAT,
                            &g_doseBumpCtx[i * 2 + 1]);
        lv_obj_t* pl = lv_label_create(plus);
        lv_label_set_text(pl, "+");
        lv_obj_center(pl);
    }

    lv_obj_t* save = lv_button_create(c);
    lv_obj_set_width(save, lv_pct(100));
    lv_obj_set_height(save, 40);
    styleActionButton(save, kColAccent2);
    lv_obj_add_event_cb(save, doseSaveCb, LV_EVENT_CLICKED, nullptr);
    lv_obj_t* sl = lv_label_create(save);
    lv_label_set_text(sl, tr(Str::SAVE));
    lv_obj_center(sl);

    lv_screen_load_anim(lv_obj_get_parent(c), LV_SCR_LOAD_ANIM_FADE_IN, 150, 0, true);
}

// ---- dil ----

void languageCb(lv_event_t*) { open(ScreenId::Language); }

}  // namespace

void debugOpenTimeSet() { timeSetCb(nullptr); }

lv_obj_t* buildSettings() {
    g_brightVal = nullptr;
    g_confirm = nullptr;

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

    // CST826 kapasitif: dokunmatik kalibrasyonu gerekmiyor, buton kaldirildi.
    navButton(c, tr(Str::DOSE_CALIB), doseCalibCb, kColText);
    navButton(c, tr(Str::WIPE_DATA), wipeAskCb, kColHigh);
    navButton(c, tr(Str::ABOUT), aboutCb, kColText);

    return lv_obj_get_parent(c);
}

}  // namespace ui
