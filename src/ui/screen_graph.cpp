#include <lvgl.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>

#include "model/parameter.h"
#include "model/record.h"
#include "services/test_store.h"
#include "ui/theme.h"
#include "ui/ui.h"

namespace ui {

using mixn::ParamInfo;
using mixn::ParamType;
using mixn::Record;
using mixn::Status;

namespace {

constexpr int kMaxPoints = 12;

int g_param = 0;  // ParamType indeksi; ekranlar arasi korunur

// chart int'leri icin olcek (gosterim hassasiyetine gore)
int32_t chartScale(ParamType t) {
    switch (mixn::paramInfo(t).decimals) {
        case 0:  return 1;
        case 1:  return 100;
        default: return 1000;
    }
}

void paramCb(lv_event_t* e) {
    auto* bm = static_cast<lv_obj_t*>(lv_event_get_target(e));
    uint32_t sel = lv_buttonmatrix_get_selected_button(bm);
    if (sel == LV_BUTTONMATRIX_BUTTON_NONE) return;
    g_param = static_cast<int>(sel);
    open(ScreenId::Graph);
}

}  // namespace

lv_obj_t* buildGraph() {
    lv_obj_t* c = makeScreen(tr(Str::GRAPH), /*showBack=*/true);
    lv_obj_set_flex_align(c, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(c, 8, 0);

    const auto type = static_cast<ParamType>(g_param);
    const ParamInfo& p = mixn::paramInfo(type);

    // ---- parametre secici ----
    static const char* kMap[] = {"KH", "Ca", "Mg", "NO3", "PO4", ""};
    lv_obj_t* bm = lv_buttonmatrix_create(c);
    lv_buttonmatrix_set_map(bm, kMap);
    lv_buttonmatrix_set_one_checked(bm, true);
    lv_obj_set_size(bm, lv_pct(100), 34);
    lv_obj_set_style_bg_opa(bm, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(bm, 0, 0);
    lv_obj_set_style_pad_all(bm, 0, 0);
    lv_obj_set_style_pad_gap(bm, 4, 0);
    lv_obj_set_style_text_font(bm, &mixn_font_14, LV_PART_ITEMS);
    lv_obj_set_style_radius(bm, 6, LV_PART_ITEMS);
    lv_obj_set_style_bg_opa(bm, LV_OPA_COVER, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(bm, lv_color_hex(kColSurface), LV_PART_ITEMS);
    lv_obj_set_style_text_color(bm, lv_color_hex(kColMuted), LV_PART_ITEMS);
    lv_obj_set_style_bg_color(bm, lv_color_hex(kColAccent),
                             LV_PART_ITEMS | LV_STATE_CHECKED);
    lv_obj_set_style_text_color(bm, lv_color_hex(kColText),
                               LV_PART_ITEMS | LV_STATE_CHECKED);
    lv_buttonmatrix_set_button_ctrl(bm, static_cast<uint32_t>(g_param),
                                    LV_BUTTONMATRIX_CTRL_CHECKED);
    lv_obj_add_event_cb(bm, paramCb, LV_EVENT_VALUE_CHANGED, nullptr);

    // ---- veri ----
    Record recs[kMaxPoints];
    size_t n = store().recentOfType(type, recs, kMaxPoints);  // eski -> yeni

    if (n < 2) {
        lv_obj_t* msg = lv_label_create(c);
        lv_label_set_text(msg, tr(n == 0 ? Str::GRAPH_EMPTY : Str::GRAPH_NEED_TWO));
        lv_label_set_long_mode(msg, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(msg, lv_pct(100));
        lv_obj_set_style_text_align(msg, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_color(msg, lv_color_hex(kColMuted), 0);
        lv_obj_set_style_pad_top(msg, 40, 0);
        return lv_obj_get_parent(c);
    }

    const float loBound = p.idealLow;
    const float hiBound = p.idealHigh;

    float dmin = recs[0].value, dmax = dmin;
    for (size_t i = 0; i < n; ++i) {
        dmin = fminf(dmin, recs[i].value);
        dmax = fmaxf(dmax, recs[i].value);
    }
    float vmin = fminf(dmin, loBound);
    float vmax = fmaxf(dmax, hiBound);
    float pad = (vmax - vmin) * 0.12f;
    if (pad < 1e-6f) pad = fmaxf(p.step, 1.0f);
    vmin -= pad;
    vmax += pad;

    const int32_t scale = chartScale(type);

    // ---- chart ----
    lv_obj_t* chart = lv_chart_create(c);
    lv_obj_set_width(chart, lv_pct(100));
    lv_obj_set_height(chart, 120);
    lv_obj_set_flex_grow(chart, 1);  // kalan alani doldur
    lv_obj_set_style_bg_color(chart, lv_color_hex(kColSurface), 0);
    lv_obj_set_style_bg_opa(chart, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(chart, 8, 0);
    lv_obj_set_style_border_width(chart, 0, 0);
    lv_obj_set_style_pad_all(chart, 8, 0);
    lv_obj_set_style_line_color(chart, lv_color_hex(kColSurface2), LV_PART_MAIN);
    lv_obj_set_style_size(chart, 4, 4, LV_PART_INDICATOR);
    lv_chart_set_type(chart, LV_CHART_TYPE_LINE);
    lv_chart_set_div_line_count(chart, 4, 0);
    lv_chart_set_point_count(chart, static_cast<uint32_t>(n));
    lv_chart_set_range(chart, LV_CHART_AXIS_PRIMARY_Y,
                       static_cast<int32_t>(lroundf(vmin * scale)),
                       static_cast<int32_t>(lroundf(vmax * scale)));

    lv_chart_series_t* sLo =
        lv_chart_add_series(chart, lv_color_hex(kColIdeal), LV_CHART_AXIS_PRIMARY_Y);
    lv_chart_series_t* sHi =
        lv_chart_add_series(chart, lv_color_hex(kColIdeal), LV_CHART_AXIS_PRIMARY_Y);
    lv_chart_series_t* sVal =
        lv_chart_add_series(chart, lv_color_hex(kColAccent2), LV_CHART_AXIS_PRIMARY_Y);

    const int32_t lo_i = static_cast<int32_t>(lroundf(loBound * scale));
    const int32_t hi_i = static_cast<int32_t>(lroundf(hiBound * scale));
    for (size_t i = 0; i < n; ++i) {
        lv_chart_set_value_by_id(chart, sLo, i, lo_i);
        lv_chart_set_value_by_id(chart, sHi, i, hi_i);
        lv_chart_set_value_by_id(
            chart, sVal, i,
            static_cast<int32_t>(lroundf(recs[i].value * scale)));
    }

    // ---- ozet ----
    const Record& last = recs[n - 1];
    const Status st = mixn::paramStatus(type, last.value);

    lv_obj_t* row = lv_obj_create(c);
    lv_obj_set_size(row, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row, 0, 0);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(row, 2, 0);
    lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);

    char v[16];
    displayValue(type, last.value, v, sizeof(v));
    lv_obj_t* lastLbl = lv_label_create(row);
    lv_label_set_text_fmt(lastLbl, tr(Str::GRAPH_LAST_FMT), v, displayUnit(type),
                          i18n::statusName(st));
    lv_obj_set_style_text_color(lastLbl, statusColor(st), 0);
    lv_obj_set_style_text_font(lastLbl, &mixn_font_16, 0);

    char lo[16], hi[16];
    displayValue(type, dmin, lo, sizeof(lo));
    displayValue(type, dmax, hi, sizeof(hi));
    lv_obj_t* rng = lv_label_create(row);
    lv_label_set_text_fmt(rng, tr(Str::GRAPH_RANGE_FMT),
                          static_cast<unsigned>(n), lo, hi, displayUnit(type));
    lv_obj_set_style_text_color(rng, lv_color_hex(kColMuted), 0);
    lv_obj_set_style_text_font(rng, &mixn_font_14, 0);

    return lv_obj_get_parent(c);
}

}  // namespace ui
