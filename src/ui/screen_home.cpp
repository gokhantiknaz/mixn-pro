#include <lvgl.h>
#include <stdint.h>
#include <stdio.h>

#include "model/parameter.h"
#include "model/record.h"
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

// Bir parametre icin kompakt "son ne zaman" rozeti: nokta + kod + kisa sure,
// dikey mini kart. Tam satir yerine (yer tasarrufu) tek sirada 5 tanesi yan yana.
lv_obj_t* lastTestChip(lv_obj_t* parent, ParamType type) {
    const ParamInfo& p = mixn::paramInfo(type);

    lv_obj_t* chip = lv_obj_create(parent);
    lv_obj_set_size(chip, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(chip, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(chip, 0, 0);
    lv_obj_set_style_pad_all(chip, 0, 0);
    lv_obj_remove_flag(chip, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(chip, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(chip, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(chip, 1, 0);

    Record r;
    const bool has = store().recentOfType(type, &r, 1) > 0;
    const lv_color_t textColor =
        has ? statusColor(mixn::paramStatus(type, r.value)) : lv_color_hex(kColFaint);

    lv_obj_t* code = lv_label_create(chip);
    lv_label_set_text(code, p.code);
    lv_obj_set_style_text_color(code, textColor, 0);
    lv_obj_set_style_text_font(code, fontLabel(), 0);

    char buf[16];
    if (has) {
        displayValue(type, r.value, buf, sizeof(buf));
    } else {
        snprintf(buf, sizeof(buf), "-");
    }
    lv_obj_t* val = lv_label_create(chip);
    lv_label_set_text(val, buf);
    lv_obj_set_style_text_color(val, lv_color_hex(has ? kColText : kColFaint), 0);
    lv_obj_set_style_text_font(val, fontLabel(), 0);
    return chip;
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

    // --- Son Testler (her parametre icin en son ne zaman olculdu) ---
    lv_obj_t* lastRow = bareBox(c, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(lastRow, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    for (int i = 0; i < static_cast<int>(ParamType::COUNT); ++i) {
        lastTestChip(lastRow, static_cast<ParamType>(i));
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
