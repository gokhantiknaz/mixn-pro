// AquaWiz (Ultra U6, U11; Pro'ya P27): pano (KH, pH, 24 saat grafik, doz/solusyon/prob) +
// hesap ayari + gunluk doz + ana ekran seridi. Veri net::awSnapshot / awReadings'ten; ekran
// ui::tick'te veri degisince yeniden kurulur. Salt okunur: AquaWiz ayarlarina yazilmaz.
// 320x480 dikey: Ultra'nin iki gorunumu (gosterge / kartlar + grafik) tek ekranda (P28).
#include <lvgl.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "model/aquawiz.h"
#include "model/parameter.h"
#include "net/net.h"
#include "services/settings.h"
#include "ui/theme.h"
#include "ui/ui.h"

namespace ui {

using mixn::aw::DeviceInfo;
using mixn::aw::Reading;

namespace {

constexpr uint32_t kColPh = 0xB58CFF;  // pH cizgisi / etiketi (durum renklerinden ayri)

// "8.42" -> dile gore "8,42". NAN -> "-".
void fmtNum(float v, int decimals, char* out, int cap) {
    if (isnan(v)) {
        snprintf(out, cap, "-");
        return;
    }
    snprintf(out, cap, "%.*f", decimals, static_cast<double>(v));
    i18n::localizeNumber(out);
}

// KH rengi: AquaWiz'in kendi hedefi +/- sapmasina gore, yoksa MixN ideal araligina gore.
lv_color_t khColor(float kh, const net::AwSnapshot& s) {
    if (s.hasInfo && !isnan(s.info.khTarget) && !isnan(s.info.khDeviation) &&
        s.info.khDeviation > 0.0f) {
        if (kh < s.info.khTarget - s.info.khDeviation) return lv_color_hex(kColLow);
        if (kh > s.info.khTarget + s.info.khDeviation) return lv_color_hex(kColHigh);
        return lv_color_hex(kColIdeal);
    }
    return statusColor(mixn::paramStatus(mixn::ParamType::KH, kh));
}

lv_obj_t* label(lv_obj_t* parent, const char* txt, const lv_font_t* font, uint32_t col) {
    lv_obj_t* l = lv_label_create(parent);
    lv_label_set_text(l, txt);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(col), 0);
    return l;
}

lv_obj_t* cardBox(lv_obj_t* parent, int pad) {
    lv_obj_t* o = lv_obj_create(parent);
    styleCard(o);
    lv_obj_set_style_pad_all(o, pad, 0);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(o, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(o, 2, 0);
    lv_obj_set_height(o, LV_SIZE_CONTENT);  // cagiran buyutebilir (flex_grow)
    return o;
}

lv_obj_t* dot(lv_obj_t* parent, lv_color_t col, int size = 10) {
    lv_obj_t* d = lv_obj_create(parent);
    lv_obj_set_size(d, size, size);
    lv_obj_set_style_radius(d, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(d, 0, 0);
    lv_obj_set_style_bg_color(d, col, 0);
    lv_obj_remove_flag(d, LV_OBJ_FLAG_CLICKABLE);
    return d;
}

void navCb(lv_event_t* e) {
    open(static_cast<ScreenId>(reinterpret_cast<intptr_t>(lv_event_get_user_data(e))));
}

lv_obj_t* button(lv_obj_t* parent, const char* txt, uint32_t bg, lv_event_cb_t cb,
                 void* user = nullptr) {
    lv_obj_t* b = lv_button_create(parent);
    lv_obj_set_size(b, lv_pct(100), kRowHSm);
    styleActionButton(b, bg);
    lv_obj_set_style_opa(b, LV_OPA_40, LV_STATE_DISABLED);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, user);
    lv_obj_t* l = lv_label_create(b);
    lv_label_set_text(l, txt);
    lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
    lv_obj_set_style_max_width(l, lv_pct(100), 0);
    lv_obj_center(l);
    return b;
}

// ---------------- pano ----------------

Reading g_rd[net::kAwMaxReadings];

void buildChart(lv_obj_t* parent, const net::AwSnapshot& s) {
    const int total = net::awReadings(g_rd, net::kAwMaxReadings);
    // son 24 saat (son olcume gore; veri eskiyse de bir sey gorunsun)
    int first = total;
    while (first > 0 && g_rd[first - 1].ts >= s.latest.ts - 24 * 3600) --first;
    const Reading* r = g_rd + first;
    const int n = total - first;

    lv_obj_t* cardO = cardBox(parent, 8);
    lv_obj_set_width(cardO, lv_pct(100));
    lv_obj_set_flex_grow(cardO, 1);

    float kmin = 99, kmax = -99, pmin = 99, pmax = -99;
    for (int i = 0; i < n; ++i) {
        kmin = fminf(kmin, r[i].kh);
        kmax = fmaxf(kmax, r[i].kh);
        if (!isnan(r[i].ph)) {
            pmin = fminf(pmin, r[i].ph);
            pmax = fmaxf(pmax, r[i].ph);
        }
    }

    // baslik satiri: "24 saat  KH  pH" - araliklar gosterge kartlarinda, burada renk anahtari
    lv_obj_t* head = box(cardO, LV_FLEX_FLOW_ROW, 12);
    lv_obj_set_width(head, lv_pct(100));
    label(head, tr(Str::AW_24H), fontLabel(), kColMuted);
    if (n > 0) label(head, LV_SYMBOL_MINUS " KH", fontLabel(), kColAccent2);
    if (pmax > 0) label(head, LV_SYMBOL_MINUS " pH", fontLabel(), kColPh);

    if (n < 2) {
        lv_obj_t* m = label(cardO, tr(Str::AW_NO_DATA), fontBody(), kColFaint);
        lv_obj_set_style_pad_top(m, 24, 0);
        lv_obj_set_style_align(m, LV_ALIGN_CENTER, 0);
        return;
    }

    // eksenler: KH (sol) hedefi de kapsasin; pH (sag) ayri olcek
    float kLo = kmin, kHi = kmax;
    const bool tgt = s.hasInfo && !isnan(s.info.khTarget);
    if (tgt) {
        kLo = fminf(kLo, s.info.khTarget);
        kHi = fmaxf(kHi, s.info.khTarget);
    }
    const float kPad = fmaxf((kHi - kLo) * 0.15f, 0.1f);
    const float pPad = fmaxf((pmax - pmin) * 0.15f, 0.05f);

    lv_obj_t* ch = lv_chart_create(cardO);
    lv_obj_set_width(ch, lv_pct(100));
    lv_obj_set_flex_grow(ch, 1);
    lv_obj_set_style_bg_opa(ch, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(ch, 0, 0);
    lv_obj_set_style_pad_all(ch, 2, 0);
    lv_obj_set_style_line_color(ch, lv_color_hex(kColSurface2), LV_PART_MAIN);
    lv_obj_set_style_size(ch, 0, 0, LV_PART_INDICATOR);  // nokta yok, sadece cizgi
    lv_obj_set_style_line_width(ch, 2, LV_PART_ITEMS);
    lv_chart_set_type(ch, LV_CHART_TYPE_LINE);
    lv_chart_set_div_line_count(ch, 3, 0);
    lv_chart_set_point_count(ch, static_cast<uint32_t>(n));
    lv_chart_set_range(ch, LV_CHART_AXIS_PRIMARY_Y, lroundf((kLo - kPad) * 1000),
                       lroundf((kHi + kPad) * 1000));
    if (pmax > 0)
        lv_chart_set_range(ch, LV_CHART_AXIS_SECONDARY_Y, lroundf((pmin - pPad) * 1000),
                           lroundf((pmax + pPad) * 1000));

    lv_chart_series_t* sT = nullptr;
    if (tgt) sT = lv_chart_add_series(ch, lv_color_hex(kColIdeal), LV_CHART_AXIS_PRIMARY_Y);
    lv_chart_series_t* sP =
        pmax > 0 ? lv_chart_add_series(ch, lv_color_hex(kColPh), LV_CHART_AXIS_SECONDARY_Y)
                 : nullptr;
    lv_chart_series_t* sK =
        lv_chart_add_series(ch, lv_color_hex(kColAccent2), LV_CHART_AXIS_PRIMARY_Y);
    for (int i = 0; i < n; ++i) {
        lv_chart_set_value_by_id(ch, sK, i, lroundf(r[i].kh * 1000));
        if (sP)
            lv_chart_set_value_by_id(ch, sP, i,
                                     isnan(r[i].ph) ? LV_CHART_POINT_NONE : lroundf(r[i].ph * 1000));
        if (sT) lv_chart_set_value_by_id(ch, sT, i, lroundf(s.info.khTarget * 1000));
    }
}

// ---------------- gosterge gorunumu (U14) ----------------
// 270 derecelik halka: dista ince bolge halkasi (dusuk / ideal / yuksek), ortada iz,
// izin uzerinde son 24 saatin min-max bandi, olcum = izdeki renkli dugme. Ortada deger.

constexpr int kArcDeg = 270;
constexpr int kArcRot = 135;  // 0 derece = sol alt, saat yonunde
// 320 px'te iki gosterge yan yana: kart (320 - 2x8 - 8) / 2 = 148, ic 140 px.
constexpr int kGaugeD = 136;
constexpr int kZoneW = 4;
constexpr int kTrackInset = 7;  // bolge halkasi + bosluk
constexpr int kTrackW = 10;
// olcek uc etiketleri: iz yaricapi x sin45 kadar yanda, alttaki bosluga
constexpr int kEndDx = (kGaugeD - 2 * kTrackInset) / 2 * 7071 / 10000;  // 43
constexpr int kEndDy = kGaugeD / 2 - 12;
// Resif pH'i: ideal 7,8-8,4 (sabit, AquaWiz'den gelmiyor)
constexpr float kPhLo = 7.6f, kPhHi = 8.6f, kPhIdealLo = 7.8f, kPhIdealHi = 8.4f;

struct Gauge {
    float lo, hi;            // olcek
    float zLo, zHi;          // ideal bolge
    float value;             // NAN = olcum yok
    float bandLo, bandHi;    // son 24 saat (NAN = yok)
    int ticks, majorEvery;   // olcek cizgileri
    int scaleDecimals;       // uc etiketleri
    const char* title;
    const char* unit;        // nullptr = yok
    lv_color_t bandCol;
};

int toDeg(const Gauge& g, float v) {
    float f = (v - g.lo) / (g.hi - g.lo);
    if (f < 0) f = 0;
    if (f > 1) f = 1;
    return static_cast<int>(lroundf(f * kArcDeg));
}

lv_color_t gaugeColor(const Gauge& g, float v) {
    if (v < g.zLo) return lv_color_hex(kColLow);
    if (v > g.zHi) return lv_color_hex(kColHigh);
    return lv_color_hex(kColIdeal);
}

// Tek parca yay: arka plani [a, b] derece, gostergesi/dugmesi yok.
lv_obj_t* arcSeg(lv_obj_t* parent, int size, int width, int a, int b, lv_color_t col,
                 lv_opa_t opa, bool rounded) {
    if (b - a < 2) {  // cok kisa: en az gorunur bir parca
        const int mid = (a + b) / 2;
        a = mid - 1;
        b = mid + 1;
    }
    lv_obj_t* o = lv_arc_create(parent);
    lv_obj_set_size(o, size, size);
    lv_obj_center(o);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_style(o, nullptr, LV_PART_KNOB);
    lv_obj_set_style_arc_opa(o, LV_OPA_TRANSP, LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(o, LV_OPA_TRANSP, 0);
    lv_obj_set_style_pad_all(o, 0, 0);
    lv_obj_set_style_arc_width(o, width, 0);
    lv_obj_set_style_arc_color(o, col, 0);
    lv_obj_set_style_arc_opa(o, opa, 0);
    lv_obj_set_style_arc_rounded(o, rounded, 0);
    lv_arc_set_rotation(o, kArcRot);
    lv_arc_set_bg_angles(o, a, b);
    return o;
}

void buildGauge(lv_obj_t* parent, const Gauge& g) {
    lv_obj_t* w = lv_obj_create(parent);
    lv_obj_remove_style_all(w);
    lv_obj_set_size(w, kGaugeD, kGaugeD);
    lv_obj_remove_flag(w, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(w, LV_OBJ_FLAG_CLICKABLE);

    // bolgeler (dis halka)
    const int zl = toDeg(g, g.zLo), zh = toDeg(g, g.zHi);
    if (zl > 0) arcSeg(w, kGaugeD, kZoneW, 0, zl, lv_color_hex(kColLow), LV_OPA_80, false);
    arcSeg(w, kGaugeD, kZoneW, zl, zh, lv_color_hex(kColIdeal), LV_OPA_80, false);
    if (zh < kArcDeg)
        arcSeg(w, kGaugeD, kZoneW, zh, kArcDeg, lv_color_hex(kColHigh), LV_OPA_80, false);

    // iz + 24 saat bandi
    const int td = kGaugeD - 2 * kTrackInset;
    arcSeg(w, td, kTrackW, 0, kArcDeg, lv_color_hex(kColSurface2), LV_OPA_COVER, true);
    if (!isnan(g.bandLo) && !isnan(g.bandHi))
        arcSeg(w, td, kTrackW, toDeg(g, g.bandLo), toDeg(g, g.bandHi), g.bandCol, LV_OPA_60,
               true);

    // olcek cizgileri (izin icinde)
    const int sd = td - 2 * kTrackW - 8;
    lv_obj_t* sc = lv_scale_create(w);
    lv_obj_set_size(sc, sd, sd);
    lv_obj_center(sc);
    lv_obj_remove_flag(sc, LV_OBJ_FLAG_CLICKABLE);
    lv_scale_set_mode(sc, LV_SCALE_MODE_ROUND_INNER);
    lv_scale_set_angle_range(sc, kArcDeg);
    lv_scale_set_rotation(sc, kArcRot);
    lv_scale_set_range(sc, 0, g.ticks - 1);
    lv_scale_set_total_tick_count(sc, g.ticks);
    lv_scale_set_major_tick_every(sc, g.majorEvery);
    lv_scale_set_label_show(sc, false);
    lv_obj_set_style_bg_opa(sc, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(sc, 0, 0);
    lv_obj_set_style_pad_all(sc, 0, 0);
    lv_obj_set_style_arc_width(sc, 0, 0);
    lv_obj_set_style_arc_opa(sc, LV_OPA_TRANSP, 0);
    lv_obj_set_style_length(sc, 3, LV_PART_ITEMS);
    lv_obj_set_style_line_width(sc, 1, LV_PART_ITEMS);
    lv_obj_set_style_line_color(sc, lv_color_hex(kColLine), LV_PART_ITEMS);
    lv_obj_set_style_length(sc, 6, LV_PART_INDICATOR);
    lv_obj_set_style_line_width(sc, 2, LV_PART_INDICATOR);
    lv_obj_set_style_line_color(sc, lv_color_hex(kColFaint), LV_PART_INDICATOR);

    // olcum dugmesi
    if (!isnan(g.value)) {
        lv_obj_t* k = lv_arc_create(w);
        lv_obj_set_size(k, td, td);
        lv_obj_center(k);
        lv_obj_remove_flag(k, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_bg_opa(k, LV_OPA_TRANSP, 0);
        lv_obj_set_style_pad_all(k, 0, 0);
        lv_obj_set_style_arc_opa(k, LV_OPA_TRANSP, 0);
        lv_obj_set_style_arc_opa(k, LV_OPA_TRANSP, LV_PART_INDICATOR);
        lv_obj_set_style_arc_width(k, kTrackW, 0);
        lv_obj_set_style_arc_width(k, kTrackW, LV_PART_INDICATOR);
        lv_obj_set_style_bg_color(k, gaugeColor(g, g.value), LV_PART_KNOB);
        lv_obj_set_style_bg_opa(k, LV_OPA_COVER, LV_PART_KNOB);
        lv_obj_set_style_border_color(k, lv_color_hex(kColText), LV_PART_KNOB);
        lv_obj_set_style_border_width(k, 3, LV_PART_KNOB);
        lv_obj_set_style_pad_all(k, 3, LV_PART_KNOB);
        lv_obj_set_style_shadow_width(k, 0, LV_PART_KNOB);
        lv_arc_set_rotation(k, kArcRot);
        lv_arc_set_bg_angles(k, 0, kArcDeg);
        lv_arc_set_range(k, 0, kArcDeg);
        lv_arc_set_value(k, toDeg(g, g.value));
    }

    // orta: deger + birim (halka ici ~98 px: 42 px rakam sigmaz, 28 px)
    char v[12];
    lv_obj_t* mid = box(w, LV_FLEX_FLOW_COLUMN, 0);
    lv_obj_set_flex_align(mid, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_align(mid, LV_ALIGN_CENTER, 0, g.unit ? 0 : -4);
    lv_obj_t* t = label(mid, g.title, fontLabel(), kColMuted);
    lv_obj_set_style_pad_bottom(t, -2, 0);
    fmtNum(g.value, 2, v, sizeof(v));
    label(mid, v, fontH1(), isnan(g.value) ? kColFaint : kColText);
    if (g.unit) {
        lv_obj_t* u = label(mid, g.unit, fontLabel(), kColMuted);
        lv_obj_set_style_pad_top(u, -2, 0);
    }

    // alt bosluk: olcek uclari (24 saat araligi kartta, gostergenin altinda)
    fmtNum(g.lo, g.scaleDecimals, v, sizeof(v));
    lv_obj_align(label(w, v, fontLabel(), kColFaint), LV_ALIGN_CENTER, -kEndDx, kEndDy);
    fmtNum(g.hi, g.scaleDecimals, v, sizeof(v));
    lv_obj_align(label(w, v, fontLabel(), kColFaint), LV_ALIGN_CENTER, kEndDx, kEndDy);
}

// Gosterge karti: gosterge + altinda 24 saat araligi + tek satir.
lv_obj_t* gaugeCard(lv_obj_t* parent, const Gauge& g, const char* foot) {
    lv_obj_t* cd = cardBox(parent, 4);
    lv_obj_set_height(cd, lv_pct(100));
    lv_obj_set_width(cd, 1);
    lv_obj_set_flex_grow(cd, 1);
    lv_obj_set_flex_align(cd, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(cd, 0, 0);
    buildGauge(cd, g);
    char buf[28] = " ";
    if (!isnan(g.bandLo) && !isnan(g.bandHi)) {
        char a[12], b[12];
        fmtNum(g.bandLo, 2, a, sizeof(a));
        fmtNum(g.bandHi, 2, b, sizeof(b));
        lv_snprintf(buf, sizeof(buf), "%s-%s", a, b);
    }
    lv_obj_t* r = label(cd, buf, fontLabel(), kColText);
    lv_obj_set_style_text_color(r, g.bandCol, 0);
    lv_obj_set_style_pad_top(r, -4, 0);
    lv_obj_t* f = label(cd, foot ? foot : " ", fontLabel(), kColMuted);
    lv_label_set_long_mode(f, LV_LABEL_LONG_DOT);
    lv_obj_set_style_max_width(f, lv_pct(100), 0);
    return cd;
}

// Dokununca ekran acan kart (basili hali acik yuzey).
void tappable(lv_obj_t* o, ScreenId target) {
    lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(o, lv_color_hex(kColSurface2), LV_STATE_PRESSED);
    lv_obj_add_event_cb(o, navCb, LV_EVENT_CLICKED,
                        reinterpret_cast<void*>(static_cast<intptr_t>(target)));
}

// Alt siradaki kutucuk: esit genislik, tam yukseklik, icerik ustten.
lv_obj_t* sideCard(lv_obj_t* parent) {
    lv_obj_t* t = cardBox(parent, 6);
    lv_obj_set_height(t, lv_pct(100));
    lv_obj_set_width(t, 1);
    lv_obj_set_flex_grow(t, 1);
    lv_obj_set_style_pad_hor(t, 8, 0);
    lv_obj_set_flex_align(t, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    return t;
}

// Kutucuk basligi (sigmazsa "...").
lv_obj_t* tileTitle(lv_obj_t* parent, const char* txt) {
    lv_obj_t* t = label(parent, txt, fontLabel(), kColMuted);
    lv_label_set_long_mode(t, LV_LABEL_LONG_DOT);
    lv_obj_set_width(t, lv_pct(100));
    return t;
}

// "16 ml" / "9,3 ml" / "-"
void fmtMl(float ml, char* out, int cap) {
    if (isnan(ml)) {
        lv_snprintf(out, cap, "-");
        return;
    }
    char v[12];
    fmtNum(ml, ml < 10 ? 1 : 0, v, sizeof(v));
    lv_snprintf(out, cap, "%s ml", v);
}

// "+0,97 dKH" (1 dKH icin ml biliniyorsa); yoksa false.
bool fmtDkh(float ml, const net::AwSnapshot& s, char* out, int cap) {
    if (isnan(ml) || !s.hasInfo || s.info.mlPerDkh <= 0) return false;
    char v[12];
    fmtNum(ml / static_cast<float>(s.info.mlPerDkh), 2, v, sizeof(v));
    lv_snprintf(out, cap, "+%s dKH", v);
    return true;
}

time_t uiNow(const net::AwSnapshot& s) {
    const time_t n = nowTs();
    return n > 0 ? n : s.latest.ts;
}

// Son 7 gunun gunluk ortalama dozu (ml/gun), g_rd'yi doldurur.
float avg7Dose(const net::AwSnapshot& s) {
    const int n = net::awReadings(g_rd, net::kAwMaxReadings);
    return mixn::aw::avgDailyDose(g_rd, n, uiNow(s), 7);
}

// Son 24 saatin (son olcume gore) KH / pH min-max'i. Olcum yoksa NAN.
void range24h(const net::AwSnapshot& s, float& kmin, float& kmax, float& pmin, float& pmax) {
    kmin = kmax = pmin = pmax = NAN;
    if (!s.hasReading) return;
    const int total = net::awReadings(g_rd, net::kAwMaxReadings);
    for (int i = total - 1; i >= 0 && g_rd[i].ts >= s.latest.ts - 24 * 3600; --i) {
        const Reading& r = g_rd[i];
        if (!isnan(r.kh)) {
            kmin = isnan(kmin) ? r.kh : fminf(kmin, r.kh);
            kmax = isnan(kmax) ? r.kh : fmaxf(kmax, r.kh);
        }
        if (!isnan(r.ph)) {
            pmin = isnan(pmin) ? r.ph : fminf(pmin, r.ph);
            pmax = isnan(pmax) ? r.ph : fmaxf(pmax, r.ph);
        }
    }
}

// Ust sira: KH ve pH gostergeleri yan yana.
void buildGauges(lv_obj_t* parent, const net::AwSnapshot& s) {
    lv_obj_t* row = box(parent, LV_FLEX_FLOW_ROW, 8);
    lv_obj_set_size(row, lv_pct(100), 178);

    float kmin, kmax, pmin, pmax;
    range24h(s, kmin, kmax, pmin, pmax);
    char foot[48], v[12], w[12];

    // ---- KH: olcek hedefe ortali, 3 dKH genislik, 0,5'e yuvarli ----
    Gauge kh{};
    const bool tgt = s.hasInfo && !isnan(s.info.khTarget) && s.info.khTarget > 0;
    if (tgt) {
        const float dev =
            (!isnan(s.info.khDeviation) && s.info.khDeviation > 0) ? s.info.khDeviation : 0.3f;
        kh.zLo = s.info.khTarget - dev;
        kh.zHi = s.info.khTarget + dev;
    } else {
        const mixn::ParamInfo& p = mixn::paramInfo(mixn::ParamType::KH);
        kh.zLo = p.idealLow;
        kh.zHi = p.idealHigh;
    }
    const float center = roundf((kh.zLo + kh.zHi)) / 2.0f;  // 0,5'e yuvarli
    kh.lo = center - 1.5f;
    kh.hi = center + 1.5f;
    kh.ticks = 31;
    kh.majorEvery = 5;
    kh.scaleDecimals = (fabsf(kh.lo - roundf(kh.lo)) < 0.01f) ? 0 : 1;
    kh.value = s.hasReading ? s.latest.kh : NAN;
    kh.bandLo = kmin;
    kh.bandHi = kmax;
    kh.title = "KH";
    kh.unit = "dKH";
    kh.bandCol = lv_color_hex(kColAccent2);
    const char* khFoot = nullptr;
    if (tgt) {
        fmtNum(s.info.khTarget, 2, v, sizeof(v));
        fmtNum(isnan(s.info.khDeviation) ? NAN : s.info.khDeviation, 2, w, sizeof(w));
        lv_snprintf(foot, sizeof(foot), tr(Str::AW_TARGET_FMT), v, w);
        khFoot = foot;
    }
    gaugeCard(row, kh, khFoot);

    // ---- pH ----
    Gauge ph{};
    ph.lo = kPhLo;
    ph.hi = kPhHi;
    ph.zLo = kPhIdealLo;
    ph.zHi = kPhIdealHi;
    ph.ticks = 21;
    ph.majorEvery = 4;
    ph.scaleDecimals = 1;
    ph.value = s.hasReading ? s.latest.ph : NAN;
    ph.bandLo = pmin;
    ph.bandHi = pmax;
    ph.title = "pH";
    ph.unit = nullptr;
    ph.bandCol = lv_color_hex(kColPh);
    char pfoot[48];
    const char* phFoot = nullptr;
    if (s.hasReading && !isnan(s.latest.phO)) {
        fmtNum(s.latest.phO, 2, v, sizeof(v));
        const float dp = s.latest.deltaPh();
        fmtNum(dp, 2, w, sizeof(w));
        // 140 px kart: "fark" yazisi sigmaz -> "pH(O) 8,11 (-0,07)"
        lv_snprintf(pfoot, sizeof(pfoot), "pH(O) %s (%s%s)", v,
                    (!isnan(dp) && dp > 0) ? "+" : "", w);
        phFoot = pfoot;
    }
    gaugeCard(row, ph, phFoot);
}

// Alt sira: Bugun (dokununca gunluk doz) / Kalan / pH probu.
void buildTiles(lv_obj_t* parent, const net::AwSnapshot& s) {
    lv_obj_t* row = box(parent, LV_FLEX_FLOW_ROW, 6);
    lv_obj_set_size(row, lv_pct(100), 84);
    char buf[24], v[12];

    lv_obj_t* dose = sideCard(row);
    tappable(dose, ScreenId::AwDose);
    {
        lv_obj_t* hr = box(dose, LV_FLEX_FLOW_ROW, 4);
        lv_obj_set_width(hr, lv_pct(100));
        lv_obj_set_flex_align(hr, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_t* t = label(hr, tr(Str::AW_TODAY_DOSE), fontLabel(), kColMuted);
        lv_label_set_long_mode(t, LV_LABEL_LONG_DOT);
        lv_obj_set_width(t, 1);
        lv_obj_set_flex_grow(t, 1);
        label(hr, LV_SYMBOL_RIGHT, fontLabel(), kColFaint);
        fmtMl(s.todayDoseMl, buf, sizeof(buf));
        label(dose, buf, fontH2(), kColText);
        // Bugunun KH karsiligi: AquaWiz dozaj talebi toplami; olculen artis degil (U15).
        if (fmtDkh(s.todayDoseMl, s, buf, sizeof(buf))) {
            lv_obj_t* l = label(dose, buf, fontLabel(), kColAccent2);
            lv_obj_set_style_pad_top(l, -2, 0);
        }
        const float avg = avg7Dose(s);
        if (!isnan(avg)) {
            fmtNum(avg, avg < 10 ? 1 : 0, v, sizeof(v));
            lv_snprintf(buf, sizeof(buf), tr(Str::AW_AVG_SHORT_FMT), v);
            lv_obj_t* l = label(dose, buf, fontLabel(), kColMuted);
            lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
            lv_obj_set_width(l, lv_pct(100));
            lv_obj_set_style_pad_top(l, 2, 0);
        }
    }

    lv_obj_t* sol = sideCard(row);
    {
        uint32_t col = kColText;
        if (s.hasInfo && s.info.remainingMl >= 0) {
            lv_snprintf(buf, sizeof(buf), "%d ml", s.info.remainingMl);
            if (s.info.lowSolutionMl > 0 && s.info.remainingMl <= s.info.lowSolutionMl)
                col = kColLow;
        } else {
            lv_snprintf(buf, sizeof(buf), "-");
        }
        tileTitle(sol, tr(Str::AW_REMAINING));
        label(sol, buf, fontH2(), col);
    }

    lv_obj_t* prb = sideCard(row);
    {
        const int pr = s.hasInfo ? mixn::aw::probeHealthPercent(s.info.probeRaw) : -2;
        uint32_t col = kColText;
        if (pr == -1) {
            lv_snprintf(buf, sizeof(buf), "%s", tr(Str::AW_PROBE_FAIL));
            col = kColHigh;
        } else if (pr >= 0) {
            formatPercent(pr, buf, sizeof(buf));
            if (pr < 50) col = kColLow;
        } else {
            lv_snprintf(buf, sizeof(buf), "-");
        }
        tileTitle(prb, tr(Str::AW_PROBE));
        label(prb, buf, fontH2(), col);
        // altta saglik cubugu
        if (pr >= 0) {
            lv_obj_t* b = lv_bar_create(prb);
            lv_obj_set_size(b, lv_pct(100), 6);
            lv_obj_set_style_margin_top(b, 6, 0);
            lv_bar_set_range(b, 0, 100);
            lv_bar_set_value(b, pr > 100 ? 100 : pr, LV_ANIM_OFF);
            lv_obj_set_style_bg_color(b, lv_color_hex(kColSurface2), 0);
            lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
            lv_obj_set_style_bg_color(b, lv_color_hex(col == kColText ? kColIdeal : col),
                                      LV_PART_INDICATOR);
        }
    }
}

void buildNotConfigured(lv_obj_t* c) {
    lv_obj_set_flex_align(c, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(c, 16, 0);
    lv_obj_t* l = label(c, tr(Str::AW_NOT_SET_HINT), fontBody(), kColMuted);
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(l, lv_pct(100));
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_t* b = lv_button_create(c);
    lv_obj_set_size(b, 220, kRowH);
    stylePrimaryButton(b);
    lv_obj_add_event_cb(b, navCb, LV_EVENT_CLICKED,
                        reinterpret_cast<void*>(static_cast<intptr_t>(ScreenId::AwSetup)));
    lv_obj_t* bl = lv_label_create(b);
    lv_label_set_text_fmt(bl, LV_SYMBOL_SETTINGS "  %s", tr(Str::AW_SET_UP));
    lv_obj_center(bl);
}

// ---------------- ayar (hesap) ----------------

char g_dUser[96];
char g_dPass[96];   // bos = kayitli sifre
char g_dSerial[32];
bool g_keepDraft = false;  // klavyeden donuste taslagi koru
lv_obj_t* g_setupState = nullptr;
lv_obj_t* g_setupCard = nullptr;
lv_timer_t* g_setupTimer = nullptr;
lv_obj_t* g_confirm = nullptr;

void reloadDraft() {
    g_keepDraft = true;
    refreshCurrent();
}

void editUser(lv_event_t*) {
    openTextInput(tr(Str::AW_USER), g_dUser, false, sizeof(g_dUser) - 1, [](const char* t) {
        strncpy(g_dUser, t, sizeof(g_dUser) - 1);
        reloadDraft();
    });
}
void editPass(lv_event_t*) {
    openTextInput(tr(Str::AW_PASSWORD), "", true, sizeof(g_dPass) - 1, [](const char* t) {
        strncpy(g_dPass, t, sizeof(g_dPass) - 1);
        reloadDraft();
    });
}
void editSerial(lv_event_t*) {
    openTextInput(tr(Str::AW_SERIAL), g_dSerial, false, sizeof(g_dSerial) - 1,
                  [](const char* t) {
                      // bosluklari at, buyuk harf: "kh1-00-04091 " -> "KH1-00-04091"
                      int k = 0;
                      for (const char* p = t; *p && k < static_cast<int>(sizeof(g_dSerial)) - 1; ++p) {
                          if (*p == ' ') continue;
                          g_dSerial[k++] = (*p >= 'a' && *p <= 'z') ? static_cast<char>(*p - 32) : *p;
                      }
                      g_dSerial[k] = '\0';
                      reloadDraft();
                  });
}

void connectCb(lv_event_t*) {
    net::awSetAccount(g_dUser, g_dPass, g_dSerial);
    memset(g_dPass, 0, sizeof(g_dPass));
    open(ScreenId::AquaWiz);
}
void reconnectCb(lv_event_t*) {
    net::awReconnect();
    open(ScreenId::AquaWiz);
}
void refreshCb(lv_event_t*) {
    net::awRefresh();
    open(ScreenId::AquaWiz);
}

void confirmClose() {
    if (g_confirm) lv_obj_delete(g_confirm);
    g_confirm = nullptr;
}
void removeYesCb(lv_event_t*) {
    confirmClose();
    net::awForget();
    g_dUser[0] = g_dPass[0] = g_dSerial[0] = '\0';
    open(ScreenId::AwSetup);
}
void removeAskCb(lv_event_t*) {
    g_confirm = lv_obj_create(lv_screen_active());
    lv_obj_set_size(g_confirm, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(g_confirm, lv_color_hex(kColBg), 0);
    lv_obj_set_style_bg_opa(g_confirm, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(g_confirm, 0, 0);
    lv_obj_set_style_radius(g_confirm, 0, 0);
    lv_obj_remove_flag(g_confirm, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(g_confirm, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(g_confirm, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(g_confirm, 16, 0);
    lv_obj_add_event_cb(g_confirm, [](lv_event_t* e) {
        if (lv_event_get_target(e) == g_confirm) g_confirm = nullptr;
    }, LV_EVENT_DELETE, nullptr);
    lv_obj_t* q = label(g_confirm, tr(Str::AW_REMOVE_ASK), &mixn_font_18, kColText);
    lv_obj_set_style_text_align(q, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_t* row = box(g_confirm, LV_FLEX_FLOW_ROW, 8);
    lv_obj_set_width(row, lv_pct(90));
    lv_obj_t* no = button(row, tr(Str::KEEP), kColSurface2, [](lv_event_t*) { confirmClose(); });
    lv_obj_set_width(no, 1);
    lv_obj_set_flex_grow(no, 1);
    lv_obj_t* yes = button(row, tr(Str::DELETE), 0xB23A3A, removeYesCb);
    lv_obj_set_width(yes, 1);
    lv_obj_set_flex_grow(yes, 1);
}

// Etiket + deger satiri (dokununca klavye).
void fieldRow(lv_obj_t* parent, const char* name, const char* value, uint32_t valCol,
              lv_event_cb_t cb) {
    lv_obj_t* row = lv_button_create(parent);
    lv_obj_set_size(row, lv_pct(100), 44);
    styleActionButton(row, kColSurface);
    lv_obj_set_style_pad_hor(row, 10, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, 10, 0);
    lv_obj_add_event_cb(row, cb, LV_EVENT_CLICKED, nullptr);
    label(row, name, fontLabel(), kColMuted);
    lv_obj_t* v = label(row, value, fontBody(), valCol);
    lv_label_set_long_mode(v, LV_LABEL_LONG_DOT);
    lv_obj_set_width(v, 1);
    lv_obj_set_flex_grow(v, 1);
    lv_obj_set_style_text_align(v, LV_TEXT_ALIGN_RIGHT, 0);
}

void setupTimerCb(lv_timer_t*) {
    if (!g_setupState) return;
    net::AwSnapshot s;
    net::awSnapshot(s);
    char buf[64];
    const uint32_t col = awStatusText(s, buf, sizeof(buf));
    lv_label_set_text(g_setupState, buf);
    lv_obj_set_style_text_color(g_setupState, lv_color_hex(col), 0);
}

}  // namespace

// ---------------- ortak yardimcilar ----------------

uint32_t awStatusText(const net::AwSnapshot& s, char* out, int cap) {
    using net::AwState;
    switch (s.state) {
        case AwState::NotConfigured: lv_snprintf(out, cap, "%s", tr(Str::AW_ST_NONE)); return kColFaint;
        case AwState::WaitingWifi:   lv_snprintf(out, cap, "%s", tr(Str::AW_ST_WAITING)); return kColFaint;
        case AwState::LoggingIn:     lv_snprintf(out, cap, "%s", tr(Str::AW_ST_LOGIN)); return kColAccent2;
        case AwState::Fetching:      lv_snprintf(out, cap, "%s", tr(Str::AW_ST_FETCH)); return kColAccent2;
        case AwState::Ok:            lv_snprintf(out, cap, "%s", tr(Str::AW_ST_OK)); return kColIdeal;
        case AwState::AuthRejected:  lv_snprintf(out, cap, "%s", tr(Str::AW_ST_REJECTED)); return kColLow;
        case AwState::NetError:
            lv_snprintf(out, cap, tr(Str::AW_ST_NET_FMT), s.httpCode);
            return kColLow;
        case AwState::LoginFailed:
            if (s.loginError == mixn::aw::LoginError::UserNotFound)
                lv_snprintf(out, cap, "%s", tr(Str::AW_ST_USER));
            else if (s.loginError == mixn::aw::LoginError::WrongPassword)
                lv_snprintf(out, cap, "%s", tr(Str::WRONG_PASSWORD));
            else
                lv_snprintf(out, cap, tr(Str::AW_ST_LOGIN_FAIL_FMT), s.httpCode);
            return kColHigh;
    }
    out[0] = '\0';
    return kColFaint;
}

void awAgeText(time_t ts, bool full, char* out, int cap) {
    out[0] = '\0';
    if (ts <= 0) return;
    char ago[24] = "";
    const time_t now = nowTs();
    if (now > 0 && now >= ts) {
        const long min = static_cast<long>((now - ts) / 60);
        // full degilse kisa bicim ("35 dk"): ana ekran seridinde yer dar
        if (min < 120)
            lv_snprintf(ago, sizeof(ago), tr(full ? Str::AW_AGO_MIN_FMT : Str::AW_AGE_MIN_FMT),
                        static_cast<int>(min));
        else if (min < 48 * 60)
            lv_snprintf(ago, sizeof(ago), tr(full ? Str::AW_AGO_H_FMT : Str::AW_AGE_H_FMT),
                        static_cast<int>(min / 60));
        else
            formatTs(ts, ago, sizeof(ago), 1);
    }
    if (!full) {
        lv_snprintf(out, cap, "%s", ago);
        return;
    }
    char when[24];
    formatTs(ts, when, sizeof(when), 0);
    lv_snprintf(out, cap, tr(Str::AW_LAST_FMT), when, ago);
}

void awHomeStrip(lv_obj_t* parent) {
    net::AwSnapshot s;
    net::awSnapshot(s);

    lv_obj_t* row = lv_button_create(parent);
    lv_obj_set_size(row, lv_pct(100), 32);  // eski sekmelerin yeri (P28)
    styleActionButton(row, kColSurface);
    lv_obj_set_style_pad_hor(row, 10, 0);
    lv_obj_set_style_pad_column(row, 8, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_add_event_cb(row, navCb, LV_EVENT_CLICKED,
                        reinterpret_cast<void*>(static_cast<intptr_t>(ScreenId::AquaWiz)));

    char buf[64];
    const uint32_t stCol = awStatusText(s, buf, sizeof(buf));
    const bool ok = s.state == net::AwState::Ok || s.state == net::AwState::Fetching;
    dot(row, lv_color_hex(s.hasReading && ok ? kColIdeal : stCol), 8);
    label(row, tr(Str::AQUAWIZ), fontLabel(), kColMuted);

    if (!s.hasReading) {
        lv_obj_t* l = label(row, buf, fontLabel(), stCol);
        lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
        lv_obj_set_width(l, 1);
        lv_obj_set_flex_grow(l, 1);
        return;
    }
    char v[12];
    fmtNum(s.latest.kh, 2, v, sizeof(v));
    lv_snprintf(buf, sizeof(buf), "KH %s", v);
    lv_obj_t* kh = label(row, buf, fontBody(), kColText);
    lv_obj_set_style_text_color(kh, khColor(s.latest.kh, s), 0);
    if (!isnan(s.latest.ph)) {
        fmtNum(s.latest.ph, 2, v, sizeof(v));
        lv_snprintf(buf, sizeof(buf), "pH %s", v);
        label(row, buf, fontBody(), kColText);
    }
    // sagda: sorun varsa uyari, yoksa gecen sure
    lv_obj_t* tail;
    if (!ok) {
        tail = label(row, LV_SYMBOL_WARNING, fontLabel(), stCol);
    } else {
        awAgeText(s.latest.ts, false, buf, sizeof(buf));
        tail = label(row, buf, fontLabel(), kColMuted);
        awTrackAgeLabel(tail, s.latest.ts, false);
    }
    lv_label_set_long_mode(tail, LV_LABEL_LONG_DOT);
    lv_obj_set_width(tail, 1);
    lv_obj_set_flex_grow(tail, 1);
    lv_obj_set_style_text_align(tail, LV_TEXT_ALIGN_RIGHT, 0);
}

// ---------------- ekranlar ----------------

namespace {

void statusLine(lv_obj_t* c, const net::AwSnapshot& s) {
    lv_obj_t* st = box(c, LV_FLEX_FLOW_ROW, 6);
    lv_obj_set_width(st, lv_pct(100));
    lv_obj_set_flex_align(st, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    char sb[64];
    const uint32_t stCol = awStatusText(s, sb, sizeof(sb));
    dot(st, lv_color_hex(stCol), 8);
    label(st, sb, fontLabel(), stCol);
    if (s.hasReading) {
        char ab[64];
        awAgeText(s.latest.ts, true, ab, sizeof(ab));
        lv_obj_t* age = label(st, ab, fontLabel(), kColMuted);
        lv_label_set_long_mode(age, LV_LABEL_LONG_DOT);
        lv_obj_set_width(age, 1);
        lv_obj_set_flex_grow(age, 1);
        lv_obj_set_style_text_align(age, LV_TEXT_ALIGN_RIGHT, 0);
        awTrackAgeLabel(age, s.latest.ts, true);
    }
}

}  // namespace

lv_obj_t* buildAquaWiz() {
    lv_obj_t* c = makeScreen(tr(Str::AQUAWIZ), /*showBack=*/true);
    lv_obj_t* scr = lv_obj_get_parent(c);
    if (!net::awConfigured()) {
        headerAddButton(LV_SYMBOL_SETTINGS, ScreenId::AwSetup);
        buildNotConfigured(c);
        return scr;
    }
    headerAddButton(LV_SYMBOL_SETTINGS, ScreenId::AwSetup);
    net::AwSnapshot s;
    net::awSnapshot(s);
    // 320x480: gostergeler 178 + grafik (kalan, ~110) + kutucuklar 84 + durum satiri
    lv_obj_set_style_pad_all(c, 8, 0);
    lv_obj_set_style_pad_row(c, 8, 0);
    buildGauges(c, s);
    buildChart(c, s);
    buildTiles(c, s);
    statusLine(c, s);
    return scr;
}

lv_obj_t* buildAwSetup() {
    if (!g_keepDraft) {
        strncpy(g_dUser, net::awUser(), sizeof(g_dUser) - 1);
        strncpy(g_dSerial, net::awSerial(), sizeof(g_dSerial) - 1);
        g_dPass[0] = '\0';
    }
    g_keepDraft = false;
    g_confirm = nullptr;

    lv_obj_t* c = makeScreen(tr(Str::AW_SETUP), /*showBack=*/true, ScreenId::AquaWiz);
    lv_obj_set_style_pad_row(c, 6, 0);
    lv_obj_set_flex_align(c, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    // ---- durum ----
    lv_obj_t* card = cardBox(c, 8);
    lv_obj_set_width(card, lv_pct(100));
    lv_obj_set_style_pad_hor(card, 12, 0);
    g_setupCard = card;
    lv_obj_add_event_cb(card, [](lv_event_t* e) {
        if (lv_event_get_target(e) != g_setupCard) return;
        g_setupCard = g_setupState = nullptr;
        if (g_setupTimer) {
            lv_timer_delete(g_setupTimer);
            g_setupTimer = nullptr;
        }
    }, LV_EVENT_DELETE, nullptr);
    label(card, tr(Str::AQUAWIZ), fontLabel(), kColMuted);
    g_setupState = label(card, "", fontBody(), kColFaint);
    lv_label_set_long_mode(g_setupState, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(g_setupState, lv_pct(100));
    setupTimerCb(nullptr);
    if (g_setupTimer) lv_timer_delete(g_setupTimer);
    g_setupTimer = lv_timer_create(setupTimerCb, 500, nullptr);

    // ---- alanlar ----
    const bool hasPass = g_dPass[0] || net::awHasPassword();
    fieldRow(c, tr(Str::AW_USER), g_dUser[0] ? g_dUser : tr(Str::REQUIRED),
             g_dUser[0] ? kColText : kColLow, editUser);
    fieldRow(c, tr(Str::AW_PASSWORD), hasPass ? "\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2" : tr(Str::REQUIRED),
             hasPass ? kColText : kColLow, editPass);
    fieldRow(c, tr(Str::AW_SERIAL), g_dSerial[0] ? g_dSerial : tr(Str::REQUIRED),
             g_dSerial[0] ? kColText : kColLow, editSerial);
    lv_obj_t* hint = label(c, tr(Str::AW_SESSION_HINT), fontLabel(), kColFaint);
    lv_label_set_long_mode(hint, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(hint, lv_pct(100));
    lv_obj_set_style_pad_hor(hint, 2, 0);

    // ---- eylemler: [Simdi yenile][Yeniden baglan / Baglan] ----
    lv_obj_t* acts = box(c, LV_FLEX_FLOW_ROW, 6);
    lv_obj_set_width(acts, lv_pct(100));
    lv_obj_set_style_pad_top(acts, 4, 0);
    const bool configured = net::awConfigured();
    const bool changed = strcmp(g_dUser, net::awUser()) != 0 ||
                         strcmp(g_dSerial, net::awSerial()) != 0 || g_dPass[0];
    const bool ready = g_dUser[0] && g_dSerial[0] && hasPass;
    bool needsLogin = true;
    if (configured) {
        net::AwSnapshot s;
        net::awSnapshot(s);
        needsLogin = s.state == net::AwState::AuthRejected || s.state == net::AwState::LoginFailed;
        if (s.state == net::AwState::Ok || s.state == net::AwState::NetError) {
            char rb[48];
            lv_snprintf(rb, sizeof(rb), LV_SYMBOL_REFRESH "  %s", tr(Str::AW_REFRESH));
            lv_obj_t* b = button(acts, rb, kColSurface2, refreshCb);
            lv_obj_set_width(b, 1);
            lv_obj_set_flex_grow(b, 1);
        }
    }
    char buf[48];
    lv_obj_t* main;
    if (configured && !changed) {
        // Her giris telefon uygulamasinin oturumunu dusurebilir (U11): sadece gerektiginde vurgula.
        main = button(acts, tr(Str::AW_RECONNECT), needsLogin ? kColPrimary : kColSurface2,
                      reconnectCb);
        if (!hasPass) lv_obj_add_state(main, LV_STATE_DISABLED);
    } else {
        lv_snprintf(buf, sizeof(buf), LV_SYMBOL_OK "  %s", tr(Str::AW_CONNECT));
        main = button(acts, buf, kColPrimary, connectCb);
        if (!ready) lv_obj_add_state(main, LV_STATE_DISABLED);
    }
    lv_obj_set_width(main, 1);
    lv_obj_set_flex_grow(main, 1);

    // Hesabi kaldir: yanlislikla basilmasin diye en altta, ayrik.
    if (configured) {
        lv_obj_t* spacer = box(c, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_grow(spacer, 1);
        lv_obj_t* r = button(c, tr(Str::AW_REMOVE), kColSurface, removeAskCb);
        lv_obj_set_style_text_color(r, lv_color_hex(kColHigh), 0);
    }
    return lv_obj_get_parent(c);
}

// ---------------- gunluk doz (U15) ----------------
// Ustte 7 gun ortalama / toplam, altinda son 7 gun (bugun + 6) tek tek: ml cubugu + dKH.

lv_obj_t* buildAwDose() {
    lv_obj_t* c = makeScreen(tr(Str::AW_DOSE_TITLE), /*showBack=*/true, ScreenId::AquaWiz);
    net::AwSnapshot s;
    net::awSnapshot(s);
    const time_t now = uiNow(s);
    const int n = net::awReadings(g_rd, net::kAwMaxReadings);

    struct tm tmv;
    localtime_r(&now, &tmv);
    tmv.tm_hour = tmv.tm_min = tmv.tm_sec = 0;
    const time_t today = mktime(&tmv);
    constexpr int kDays = 7;
    mixn::aw::DayDose d[kDays];
    mixn::aw::dailyDoses(g_rd, n, today, d, kDays);
    const float avg = mixn::aw::avgDailyDose(g_rd, n, now, kDays);
    float total = 0.0f;
    for (int i = 0; i < n; ++i)
        if (g_rd[i].ts > now - kDays * mixn::aw::kDayS && g_rd[i].ts <= now) total += g_rd[i].doseMl;

    lv_obj_set_style_pad_all(c, 8, 0);
    lv_obj_set_style_pad_row(c, 6, 0);
    char buf[48], v[12];

    // ---- ozet: [7 gun ortalama / ml / dKH gun]   [7 gun toplam / ml] ----
    lv_obj_t* card = cardBox(c, 8);
    lv_obj_set_width(card, lv_pct(100));
    lv_obj_set_style_pad_hor(card, 12, 0);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(card, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START,
                          LV_FLEX_ALIGN_START);
    lv_obj_t* avgCol = box(card, LV_FLEX_FLOW_COLUMN, 0);
    label(avgCol, tr(Str::AW_AVG7), fontLabel(), kColMuted);
    lv_obj_t* vr = box(avgCol, LV_FLEX_FLOW_ROW, 4);
    lv_obj_set_flex_align(vr, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    fmtNum(avg, 1, v, sizeof(v));
    label(vr, v, fontH1(), isnan(avg) ? kColFaint : kColText);
    lv_obj_t* u = label(vr, "ml", fontBody(), kColMuted);
    lv_obj_set_style_pad_bottom(u, 4, 0);
    if (fmtDkh(avg, s, v, sizeof(v))) {
        lv_snprintf(buf, sizeof(buf), "%s %s", v, tr(Str::AW_PER_DAY));
        label(avgCol, buf, fontLabel(), kColAccent2);
    }
    lv_obj_t* tot = box(card, LV_FLEX_FLOW_COLUMN, 0);
    lv_obj_set_flex_align(tot, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    label(tot, tr(Str::AW_TOTAL7), fontLabel(), kColMuted);
    fmtMl(isnan(avg) ? NAN : total, buf, sizeof(buf));
    label(tot, buf, fontH2(), kColText);

    // ---- gunler (bugun + 6) ----
    lv_obj_t* right = cardBox(c, 0);
    lv_obj_set_width(right, lv_pct(100));
    lv_obj_set_style_pad_hor(right, 10, 0);
    lv_obj_set_style_pad_ver(right, 2, 0);
    float maxMl = 0.0f;
    for (const auto& x : d)
        if (!isnan(x.ml)) maxMl = fmaxf(maxMl, x.ml);
    lv_obj_set_style_pad_row(right, 0, 0);
    for (int i = 0; i < kDays; ++i) {
        lv_obj_t* row = box(right, LV_FLEX_FLOW_ROW, 6);
        lv_obj_set_size(row, lv_pct(100), 36);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        const bool known = d[i].count > 0 && !isnan(d[i].ml);

        if (i == 0)
            lv_snprintf(buf, sizeof(buf), "%s", tr(Str::AW_TODAY_DOSE));
        else if (i == 1)
            lv_snprintf(buf, sizeof(buf), "%s", tr(Str::AW_YESTERDAY));
        else
            formatTs(d[i].start, buf, sizeof(buf), 1);
        lv_obj_t* dl = label(row, buf, fontLabel(), i == 0 ? kColAccent2 : kColMuted);
        lv_label_set_long_mode(dl, LV_LABEL_LONG_CLIP);
        lv_obj_set_width(dl, 56);

        lv_obj_t* b = lv_bar_create(row);
        lv_obj_set_height(b, 12);
        lv_obj_set_width(b, 1);
        lv_obj_set_flex_grow(b, 1);
        lv_bar_set_range(b, 0, 1000);
        lv_bar_set_value(b, known && maxMl > 0 ? lroundf(d[i].ml / maxMl * 1000) : 0, LV_ANIM_OFF);
        lv_obj_set_style_radius(b, 3, 0);
        lv_obj_set_style_radius(b, 3, LV_PART_INDICATOR);
        lv_obj_set_style_bg_color(b, lv_color_hex(kColSurface2), 0);
        lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(b, lv_color_hex(kColAccent2), LV_PART_INDICATOR);
        // bugun daha bitmedi: soluk
        lv_obj_set_style_bg_opa(b, i == 0 ? LV_OPA_50 : LV_OPA_COVER, LV_PART_INDICATOR);

        fmtMl(known ? d[i].ml : NAN, buf, sizeof(buf));
        lv_obj_t* ml = label(row, buf, fontBody(), known ? kColText : kColFaint);
        lv_obj_set_width(ml, 60);
        lv_obj_set_style_text_align(ml, LV_TEXT_ALIGN_RIGHT, 0);

        if (!known || !fmtDkh(d[i].ml, s, buf, sizeof(buf))) buf[0] = ' ';
        lv_obj_t* dk = label(row, buf, fontLabel(), kColAccent2);
        lv_label_set_long_mode(dk, LV_LABEL_LONG_CLIP);
        lv_obj_set_width(dk, 74);
        lv_obj_set_style_text_align(dk, LV_TEXT_ALIGN_RIGHT, 0);
    }

    lv_obj_t* note = label(c, tr(Str::AW_DOSE_NOTE), fontLabel(), kColFaint);
    lv_label_set_long_mode(note, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(note, lv_pct(100));
    lv_obj_set_style_pad_hor(note, 4, 0);
    return lv_obj_get_parent(c);
}

}  // namespace ui
