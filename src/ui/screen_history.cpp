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
using mixn::Status;

namespace {

// -1 = tumu, aksi halde ParamType indeksi. Ekranlar arasi korunur.
int g_filter = -1;

void openDetail(uint32_t id);

bool findById(uint32_t id, Record& out) {
    mixn::TestStore& s = store();
    Record r;
    for (size_t i = 0; i < s.count(); ++i) {
        if (s.getRecent(i, r) && r.id == id) {
            out = r;
            return true;
        }
    }
    return false;
}

// Ayni tipteki bir onceki (id kucuk) kaydi bulur - trend oku icin.
bool findPreviousOfType(ParamType type, uint32_t beforeId, Record& out) {
    mixn::TestStore& s = store();
    Record r;
    bool found = false;
    uint32_t bestId = 0;
    for (size_t i = 0; i < s.count(); ++i) {
        if (!s.getRecent(i, r)) break;
        if (r.type != type || r.id >= beforeId) continue;
        if (!found || r.id > bestId) {
            bestId = r.id;
            out = r;
            found = true;
        }
    }
    return found;
}

// ---- filtre cubugu ----

void filterCb(lv_event_t* e) {
    auto* bm = static_cast<lv_obj_t*>(lv_event_get_target(e));
    uint32_t sel = lv_buttonmatrix_get_selected_button(bm);
    if (sel == LV_BUTTONMATRIX_BUTTON_NONE) return;
    g_filter = (sel == 0) ? -1 : static_cast<int>(sel) - 1;
    open(ScreenId::History);  // yeniden kur
}

// ---- liste satiri ----

void rowCb(lv_event_t* e) {
    uint32_t id = static_cast<uint32_t>(reinterpret_cast<intptr_t>(lv_event_get_user_data(e)));
    openDetail(id);
}

void makeRow(lv_obj_t* parent, const Record& r) {
    const ParamInfo& p = mixn::paramInfo(r.type);
    const Status st = mixn::paramStatus(r.type, r.value);

    lv_obj_t* row = lv_button_create(parent);
    lv_obj_set_width(row, lv_pct(100));
    lv_obj_set_height(row, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_color(row, lv_color_hex(kColSurface), 0);
    lv_obj_set_style_bg_color(row, lv_color_hex(kColSurface2), LV_STATE_PRESSED);
    lv_obj_set_style_radius(row, 8, 0);
    lv_obj_set_style_border_width(row, 0, 0);
    lv_obj_set_style_shadow_width(row, 0, 0);
    lv_obj_set_style_pad_hor(row, 10, 0);
    lv_obj_set_style_pad_ver(row, 9, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, 8, 0);
    lv_obj_add_event_cb(row, rowCb, LV_EVENT_CLICKED,
                        reinterpret_cast<void*>(static_cast<intptr_t>(r.id)));

    lv_obj_t* dot = lv_obj_create(row);
    lv_obj_set_size(dot, 10, 10);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(dot, statusColor(st), 0);
    lv_obj_set_style_border_width(dot, 0, 0);
    lv_obj_remove_flag(dot, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* code = lv_label_create(row);
    lv_label_set_text(code, p.code);
    lv_obj_set_style_text_color(code, lv_color_hex(kColText), 0);
    lv_obj_set_style_text_font(code, &mixn_font_16, 0);
    lv_obj_set_width(code, 36);

    char buf[28];
    int n = displayValue(r.type, r.value, buf, sizeof(buf));
    snprintf(buf + n, sizeof(buf) - n, " %s", displayUnit(r.type));
    lv_obj_t* val = lv_label_create(row);
    lv_label_set_text(val, buf);
    lv_obj_set_style_text_color(val, lv_color_hex(kColText), 0);
    lv_obj_set_flex_grow(val, 1);

    lv_obj_t* idl = lv_label_create(row);
    char when[16];
    if (formatTs(r.ts, when, sizeof(when), 1)) {
        lv_label_set_text(idl, when);  // dd.MM
    } else {
        lv_label_set_text_fmt(idl, "#%u", r.id);
    }
    lv_obj_set_style_text_color(idl, lv_color_hex(kColMuted), 0);
    lv_obj_set_style_text_font(idl, &mixn_font_14, 0);

    // trend oku: bir onceki ayni tip olcume gore artis/azalis/sabit
    Record prev;
    if (findPreviousOfType(r.type, r.id, prev)) {
        lv_obj_t* trend = lv_label_create(row);
        const char* sym = (r.value > prev.value)   ? LV_SYMBOL_UP
                          : (r.value < prev.value)  ? LV_SYMBOL_DOWN
                                                     : LV_SYMBOL_MINUS;
        lv_label_set_text(trend, sym);
        lv_obj_set_style_text_color(trend, lv_color_hex(kColFaint), 0);
        lv_obj_set_style_text_font(trend, &mixn_font_14, 0);
    }
}

// ---- detay ekrani ----

void deleteCb(lv_event_t* e) {
    uint32_t id = static_cast<uint32_t>(reinterpret_cast<intptr_t>(lv_event_get_user_data(e)));
    store().removeById(id);
    open(ScreenId::History);
}

void openDetail(uint32_t id) {
    Record r;
    if (!findById(id, r)) {
        open(ScreenId::History);
        return;
    }
    const ParamInfo& p = mixn::paramInfo(r.type);
    const Status st = mixn::paramStatus(r.type, r.value);

    lv_obj_t* c = makeScreen(tr(Str::DETAIL), /*showBack=*/true, ScreenId::History);
    lv_obj_set_flex_align(c, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(c, 8, 0);

    lv_obj_t* card = lv_obj_create(c);
    lv_obj_set_width(card, lv_pct(100));
    lv_obj_set_height(card, LV_SIZE_CONTENT);
    styleCard(card);
    lv_obj_remove_flag(card, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(card, 4, 0);

    lv_obj_t* name = lv_label_create(card);
    lv_label_set_text_fmt(name, "%s  -  %s", p.code, i18n::paramName(r.type));
    lv_obj_set_style_text_color(name, lv_color_hex(kColMuted), 0);

    char v[16];
    displayValue(r.type, r.value, v, sizeof(v));
    lv_obj_t* val = lv_label_create(card);
    lv_label_set_text_fmt(val, "%s %s", v, displayUnit(r.type));
    lv_obj_set_style_text_font(val, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(val, lv_color_hex(kColText), 0);

    lv_obj_t* stl = lv_label_create(card);
    lv_label_set_text(stl, i18n::statusName(st));
    lv_obj_set_style_text_font(stl, &mixn_font_16, 0);
    lv_obj_set_style_text_color(stl, statusColor(st), 0);

    char lo[16], hi[16];
    displayValue(r.type, p.idealLow, lo, sizeof(lo));
    displayValue(r.type, p.idealHigh, hi, sizeof(hi));
    char when[32];
    if (!formatTs(r.ts, when, sizeof(when), 2)) {
        snprintf(when, sizeof(when), tr(Str::RECORD_NO_FMT), static_cast<unsigned>(r.id));
    }
    char ideal[48];
    snprintf(ideal, sizeof(ideal), tr(Str::IDEAL_RANGE_FMT), lo, hi, displayUnit(r.type));
    lv_obj_t* meta = lv_label_create(card);
    lv_label_set_text_fmt(meta, "%s\n%s", when, ideal);
    lv_obj_set_style_text_color(meta, lv_color_hex(kColMuted), 0);
    lv_obj_set_style_text_font(meta, &mixn_font_14, 0);

    if (r.note[0] != '\0') {
        lv_obj_t* note = lv_label_create(card);
        lv_label_set_text_fmt(note, tr(Str::NOTE_FMT), r.note);
        lv_obj_set_style_text_color(note, lv_color_hex(kColText), 0);
        lv_obj_set_style_text_font(note, &mixn_font_14, 0);
        lv_label_set_long_mode(note, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(note, lv_pct(100));
    }

    lv_obj_t* del = lv_button_create(c);
    lv_obj_set_width(del, lv_pct(100));
    lv_obj_set_height(del, 44);
    styleActionButton(del, 0xB23A3A);
    lv_obj_add_event_cb(del, deleteCb, LV_EVENT_CLICKED,
                        reinterpret_cast<void*>(static_cast<intptr_t>(id)));
    lv_obj_t* dl = lv_label_create(del);
    lv_label_set_text(dl, tr(Str::DELETE));
    lv_obj_center(dl);

    lv_screen_load_anim(lv_obj_get_parent(c), LV_SCR_LOAD_ANIM_FADE_IN, 150, 0, true);
}

}  // namespace

// MIXN_TOUR icin: kayit detayini dogrudan ac.
void debugOpenHistoryDetail(uint32_t id) { openDetail(id); }

lv_obj_t* buildHistory() {
    lv_obj_t* c = makeScreen(tr(Str::HISTORY), /*showBack=*/true);
    lv_obj_set_flex_align(c, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(c, 8, 0);

    // map dizisi LVGL tarafindan saklanir -> static; ilk eleman dile gore.
    static const char* kMap[] = {"", "KH", "Ca", "Mg", "NO3", "PO4", ""};
    kMap[0] = tr(Str::ALL);
    lv_obj_t* bm = lv_buttonmatrix_create(c);
    lv_buttonmatrix_set_map(bm, kMap);
    lv_buttonmatrix_set_one_checked(bm, true);
    lv_obj_set_size(bm, lv_pct(100), 34);
    lv_obj_set_style_bg_opa(bm, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(bm, 0, 0);
    lv_obj_set_style_pad_all(bm, 0, 0);
    lv_obj_set_style_pad_gap(bm, 4, 0);
    lv_obj_set_style_text_font(bm, fontLabel(), LV_PART_ITEMS);
    lv_obj_set_style_radius(bm, 8, LV_PART_ITEMS);
    lv_obj_set_style_bg_opa(bm, LV_OPA_COVER, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(bm, lv_color_hex(kColSurface), LV_PART_ITEMS);
    lv_obj_set_style_text_color(bm, lv_color_hex(kColMuted), LV_PART_ITEMS);
    lv_obj_set_style_bg_color(bm, lv_color_hex(kColPrimary),
                             LV_PART_ITEMS | LV_STATE_CHECKED);
    lv_obj_set_style_text_color(bm, lv_color_hex(kColText),
                               LV_PART_ITEMS | LV_STATE_CHECKED);
    lv_obj_set_style_border_width(bm, 1, LV_PART_ITEMS | LV_STATE_CHECKED);
    lv_obj_set_style_border_color(bm, lv_color_hex(kColPrimary),
                                  LV_PART_ITEMS | LV_STATE_CHECKED);
    uint32_t initSel = (g_filter < 0) ? 0 : static_cast<uint32_t>(g_filter) + 1;
    lv_buttonmatrix_set_button_ctrl(bm, initSel, LV_BUTTONMATRIX_CTRL_CHECKED);
    lv_obj_add_event_cb(bm, filterCb, LV_EVENT_VALUE_CHANGED, nullptr);

    lv_obj_t* list = lv_obj_create(c);
    lv_obj_set_width(list, lv_pct(100));
    lv_obj_set_flex_grow(list, 1);
    lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(list, 0, 0);
    lv_obj_set_style_pad_all(list, 0, 0);
    lv_obj_set_style_pad_row(list, 6, 0);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);

    mixn::TestStore& s = store();
    size_t shown = 0;
    Record r;
    for (size_t i = 0; i < s.count(); ++i) {
        if (!s.getRecent(i, r)) break;
        if (g_filter >= 0 && static_cast<int>(r.type) != g_filter) continue;
        makeRow(list, r);
        ++shown;
    }

    if (shown == 0) {
        lv_obj_t* empty = lv_label_create(list);
        lv_label_set_text(empty, tr(Str::NO_RECORDS));
        lv_obj_set_style_text_color(empty, lv_color_hex(kColMuted), 0);
    }

    return lv_obj_get_parent(c);
}

}  // namespace ui
