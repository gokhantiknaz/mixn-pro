#include <lvgl.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>

#include "model/dosing.h"
#include "model/parameter.h"
#include "model/record.h"
#include "services/settings.h"
#include "services/test_store.h"
#include "services/time_service.h"
#include "ui/theme.h"
#include "ui/ui.h"

namespace ui {

using mixn::ParamInfo;
using mixn::ParamType;
using mixn::Record;

namespace {

void navCb(lv_event_t* e) {
    auto id = static_cast<ScreenId>(reinterpret_cast<intptr_t>(lv_event_get_user_data(e)));
    open(id);
}

// Saydam konteyner (flex satir/sutun), kenarliksiz.
lv_obj_t* bareBox(lv_obj_t* parent, lv_flex_flow_t flow) {
    lv_obj_t* o = lv_obj_create(parent);
    lv_obj_set_width(o, lv_pct(100));
    lv_obj_set_height(o, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(o, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(o, 0, 0);
    lv_obj_set_style_pad_all(o, 0, 0);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(o, flow);
    return o;
}

// Baslikli bolum paneli.
lv_obj_t* section(lv_obj_t* parent, const char* title) {
    lv_obj_t* p = lv_obj_create(parent);
    lv_obj_set_width(p, lv_pct(100));
    lv_obj_set_height(p, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_color(p, lv_color_hex(kColSurface), 0);
    lv_obj_set_style_bg_opa(p, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(p, 12, 0);
    lv_obj_set_style_border_width(p, 0, 0);
    lv_obj_set_style_pad_all(p, 6, 0);
    lv_obj_set_style_pad_row(p, 4, 0);
    lv_obj_remove_flag(p, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(p, LV_FLEX_FLOW_COLUMN);

    lv_obj_t* l = lv_label_create(p);
    lv_label_set_text(l, title);
    lv_obj_set_style_text_color(l, lv_color_hex(kColMuted), 0);
    lv_obj_set_style_text_font(l, &mixn_font_14, 0);
    return p;
}

lv_obj_t* actionBtn(lv_obj_t* parent, const char* text, uint32_t bg, ScreenId target) {
    lv_obj_t* b = lv_button_create(parent);
    lv_obj_set_height(b, kRowHSm);
    styleActionButton(b, bg);
    lv_obj_set_style_text_font(b, fontBody(), 0);
    lv_obj_add_event_cb(b, navCb, LV_EVENT_CLICKED,
                        reinterpret_cast<void*>(static_cast<intptr_t>(target)));
    lv_obj_t* l = lv_label_create(b);
    lv_label_set_text(l, text);
    lv_obj_center(l);
    return b;
}

lv_obj_t* makeTab(lv_obj_t* parent, const char* text, bool active, ScreenId target) {
    lv_obj_t* t = lv_button_create(parent);
    lv_obj_set_flex_grow(t, 1);
    lv_obj_set_height(t, 32);
    lv_obj_set_style_bg_opa(t, LV_OPA_TRANSP, 0);
    lv_obj_set_style_shadow_width(t, 0, 0);
    lv_obj_set_style_radius(t, 0, 0);
    lv_obj_set_style_pad_all(t, 0, 0);
    lv_obj_set_style_border_width(t, active ? 2 : 1, 0);
    lv_obj_set_style_border_side(t, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_color(t, lv_color_hex(active ? kColAccent2 : kColSurface2), 0);
    if (!active) {
        lv_obj_add_event_cb(t, navCb, LV_EVENT_CLICKED,
                            reinterpret_cast<void*>(static_cast<intptr_t>(target)));
    }
    lv_obj_t* l = lv_label_create(t);
    lv_label_set_text(l, text);
    lv_obj_set_style_text_color(l, lv_color_hex(active ? kColText : kColMuted), 0);
    lv_obj_set_style_text_font(l, fontBody(), 0);
    lv_obj_center(l);
    return t;
}

// ---- Son Durum paneli ----
// Her parametre icin tek satir: durum noktasi, kod, son deger, onceki olcume gore
// ok, gecen sure (10 gunden eskiyse amber + uyari), sagda eklenecek ml ya da hedefte.
// Satira dokununca o parametrenin grafigi acilir.

constexpr int kStaleDays = 10;  // bu kadar gun test yoksa "eski" (tum parametreler)
constexpr int kStatusRowH = 31;  // 5 satir ana ekrana tam sigiyor (olculdu: 16 px bos kaliyordu)

// Takvim gunu farki (yerel saat): dun 23:00 -> bugun 08:00 = 1 gun.
int daysBetween(time_t from, time_t to) {
    struct tm a, b;
    localtime_r(&from, &a);
    localtime_r(&to, &b);
    a.tm_hour = b.tm_hour = 12;  // DST kaymasina karsi gun ortasi
    a.tm_min = b.tm_min = a.tm_sec = b.tm_sec = 0;
    const double d = difftime(mktime(&b), mktime(&a)) / 86400.0;
    return static_cast<int>(d + (d >= 0 ? 0.5 : -0.5));
}

void statusRowCb(lv_event_t* e) {
    openGraphFor(static_cast<ParamType>(reinterpret_cast<intptr_t>(lv_event_get_user_data(e))));
}

lv_obj_t* cell(lv_obj_t* row, const char* txt, uint32_t color, int width,
               lv_text_align_t align = LV_TEXT_ALIGN_LEFT) {
    lv_obj_t* l = lv_label_create(row);
    lv_label_set_text(l, txt);
    lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
    lv_obj_set_style_text_font(l, fontLabel(), 0);
    lv_obj_set_style_text_align(l, align, 0);
    lv_label_set_long_mode(l, LV_LABEL_LONG_CLIP);
    if (width > 0) lv_obj_set_width(l, width);
    return l;
}

void statusRow(lv_obj_t* parent, ParamType type) {
    const ParamInfo& p = mixn::paramInfo(type);

    lv_obj_t* row = lv_button_create(parent);
    lv_obj_set_size(row, lv_pct(100), kStatusRowH);
    lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_bg_color(row, lv_color_hex(kColSurface2), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(row, LV_OPA_COVER, LV_STATE_PRESSED);
    lv_obj_set_style_shadow_width(row, 0, 0);
    lv_obj_set_style_radius(row, 6, 0);
    lv_obj_set_style_pad_hor(row, 4, 0);
    lv_obj_set_style_pad_ver(row, 0, 0);
    lv_obj_set_style_pad_column(row, 6, 0);
    lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_add_event_cb(row, statusRowCb, LV_EVENT_CLICKED,
                        reinterpret_cast<void*>(static_cast<intptr_t>(type)));

    Record recs[2];
    const size_t n = store().recentOfType(type, recs, 2);  // eski -> yeni
    const bool has = n > 0;
    const Record& last = recs[n > 0 ? n - 1 : 0];

    lv_obj_t* dot = lv_obj_create(row);
    lv_obj_set_size(dot, 9, 9);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(dot, 0, 0);
    lv_obj_set_style_bg_color(dot, has ? statusColor(mixn::paramStatus(type, last.value))
                                       : lv_color_hex(kColSurface2), 0);
    lv_obj_remove_flag(dot, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t* code = cell(row, p.code, kColText, 34);
    lv_obj_set_style_text_font(code, fontBody(), 0);

    char buf[32];
    if (has) {
        const int k = displayValue(type, last.value, buf, sizeof(buf));
        snprintf(buf + k, sizeof(buf) - k, " %s", displayUnit(type));
    } else {
        snprintf(buf, sizeof(buf), "-");
    }
    lv_obj_t* val = cell(row, buf, has ? kColText : kColFaint, 1);
    lv_obj_set_flex_grow(val, 1);

    // onceki ayni tip olcume gore yon (notr renk: iyi/kotu yorumu yok)
    const char* trend = "";
    if (n == 2) {
        trend = recs[1].value > recs[0].value   ? LV_SYMBOL_UP
                : recs[1].value < recs[0].value ? LV_SYMBOL_DOWN
                                                : LV_SYMBOL_MINUS;
    }
    cell(row, trend, kColFaint, 12, LV_TEXT_ALIGN_CENTER);

    // gecen sure
    buf[0] = '\0';
    bool stale = false;
    const time_t now = nowTs();
    if (has && last.ts > 0 && now > 0) {
        const int days = daysBetween(static_cast<time_t>(last.ts), now);
        stale = days >= kStaleDays;
        if (!i18n::relativeDays(days, buf, sizeof(buf))) formatTs(last.ts, buf, sizeof(buf), 1);
    } else if (has && last.ts > 0) {
        formatTs(last.ts, buf, sizeof(buf), 1);  // saat ayarli degil: tarih
    }
    if (stale) {
        char t[40];
        snprintf(t, sizeof(t), LV_SYMBOL_WARNING " %s", buf);
        cell(row, t, kColLow, 70, LV_TEXT_ALIGN_RIGHT);
    } else {
        cell(row, buf, kColMuted, 70, LV_TEXT_ALIGN_RIGHT);
    }

    // dozaj: KH/Ca/Mg, hacim + urun ayarliysa; hedefteyse onay isareti
    buf[0] = '\0';
    uint32_t col = kColAccent2;
    if (has && mixn::isDosable(type)) {
        mixn::Settings& cfg = settings();
        const float target = cfg.target(type);
        if (last.value >= target) {
            if (mixn::paramStatus(type, last.value) != mixn::Status::High) {
                snprintf(buf, sizeof(buf), LV_SYMBOL_OK);
                col = kColIdeal;
            }
        } else {
            const float ml = mixn::doseMl(last.value, target, cfg.activeMlPer100L(type),
                                          cfg.tankLiters());
            if (ml > 0.0f) {
                char num[16];
                snprintf(num, sizeof(num), "%.*f", ml < 10.0f ? 1 : 0, static_cast<double>(ml));
                i18n::localizeNumber(num);
                snprintf(buf, sizeof(buf), "+%s ml", num);
            }
        }
    }
    cell(row, buf, col, 56, LV_TEXT_ALIGN_RIGHT);
}

}  // namespace

lv_obj_t* buildHome() {
    lv_obj_t* c = makeScreen("MixN", /*showBack=*/false);
    lv_obj_set_style_text_font(headerTitle(), fontH1(), 0);  // marka, 28 px (ASCII)
    lv_obj_set_style_pad_all(c, 8, 0);
    lv_obj_set_flex_align(c, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(c, 4, 0);

    // --- sekmeler ---
    lv_obj_t* tabs = bareBox(c, LV_FLEX_FLOW_ROW);
    char buf[48];
    snprintf(buf, sizeof(buf), LV_SYMBOL_LIST "  %s", tr(Str::TAB_DASHBOARD));
    makeTab(tabs, buf, /*active=*/true, ScreenId::Home);
    snprintf(buf, sizeof(buf), LV_SYMBOL_SETTINGS "  %s", tr(Str::TAB_SETTINGS));
    makeTab(tabs, buf, /*active=*/false, ScreenId::Settings);

    // --- Hizli Baslangic ---
    lv_obj_t* quick = lv_button_create(c);
    lv_obj_set_width(quick, lv_pct(100));
    lv_obj_set_height(quick, 46);
    stylePrimaryButton(quick);
    lv_obj_add_event_cb(quick, navCb, LV_EVENT_CLICKED,
                        reinterpret_cast<void*>(static_cast<intptr_t>(ScreenId::NewTest)));
    lv_obj_t* ql = lv_label_create(quick);
    lv_label_set_text_fmt(ql, LV_SYMBOL_PLAY "   %s", tr(Str::QUICK_START));
    lv_obj_center(ql);

    // --- Son Durum ---
    lv_obj_t* statusP = section(c, tr(Str::SEC_STATUS));
    lv_obj_set_style_pad_row(statusP, 0, 0);
    for (int i = 0; i < static_cast<int>(ParamType::COUNT); ++i) {
        statusRow(statusP, static_cast<ParamType>(i));
    }

    // --- Veri Yonetimi ---
    lv_obj_t* dataP = section(c, tr(Str::SEC_DATA));
    lv_obj_t* drow = bareBox(dataP, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(drow, 6, 0);
    snprintf(buf, sizeof(buf), LV_SYMBOL_REFRESH "  %s", tr(Str::HISTORY));
    lv_obj_t* histBtn = actionBtn(drow, buf, kColHistory, ScreenId::History);
    lv_obj_set_height(histBtn, 34);
    lv_obj_set_flex_grow(histBtn, 1);
    snprintf(buf, sizeof(buf), LV_SYMBOL_BARS "  %s", tr(Str::GRAPH));
    lv_obj_t* graphBtn = actionBtn(drow, buf, kColGraph, ScreenId::Graph);
    lv_obj_set_height(graphBtn, 34);
    lv_obj_set_flex_grow(graphBtn, 1);

    // --- Kontrol ---
    lv_obj_t* ctrlP = section(c, tr(Str::SEC_CONTROL));
    snprintf(buf, sizeof(buf), LV_SYMBOL_LOOP "  %s", tr(Str::STIRRER));
    lv_obj_t* crow = bareBox(ctrlP, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(crow, 6, 0);
    lv_obj_t* stir = actionBtn(crow, buf, kColSurface2, ScreenId::Stir);
    lv_obj_set_height(stir, 34);
    lv_obj_set_flex_grow(stir, 1);
    lv_obj_set_style_border_width(stir, 1, 0);
    lv_obj_set_style_border_color(stir, lv_color_hex(kColAccent), 0);
    lv_obj_set_style_border_opa(stir, LV_OPA_40, 0);
    snprintf(buf, sizeof(buf), LV_SYMBOL_TINT "  %s", tr(Str::DOSE));
    lv_obj_t* dose = actionBtn(crow, buf, kColSurface2, ScreenId::Dose);
    lv_obj_set_height(dose, 34);
    lv_obj_set_flex_grow(dose, 1);

    return lv_obj_get_parent(c);
}

}  // namespace ui
