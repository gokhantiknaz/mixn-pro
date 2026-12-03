// Urun tabanli dozaj (kaynak: ../mixn v1 screen_dose.cpp, 320x480 + dil destegi).
//   Dozaj        : akvaryum hacmi + KH/Ca/Mg kartlari (son olcum -> hedef, eklenecek ml)
//   DoseParam    : tek parametre icin hedef + urun
//   urun secici  : o parametrenin hazir urunleri + "Ozel" (ml degerini kullanici girer)
// Hesap model/dosing doseMl(): (hedef - olcum) x ml/100 L x hacim/100.
#include <lvgl.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>

#include "model/dosing.h"
#include "model/parameter.h"
#include "model/record.h"
#include "services/settings.h"
#include "services/test_store.h"
#include "ui/theme.h"
#include "ui/ui.h"

namespace ui {

using mixn::ParamInfo;
using mixn::ParamType;
using mixn::Product;
using mixn::Record;

namespace {

constexpr ParamType kDosable[] = {ParamType::KH, ParamType::CA, ParamType::MG};
constexpr int kNavRowH = 58;  // iki satirli dokunma satiri

ParamType g_editParam = ParamType::KH;  // numpad / urun secimi hangi parametre icin

// Saydam konteyner (flex satir/sutun), kenarliksiz.
lv_obj_t* bareBox(lv_obj_t* parent, lv_flex_flow_t flow) {
    lv_obj_t* o = lv_obj_create(parent);
    lv_obj_set_width(o, lv_pct(100));
    lv_obj_set_height(o, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(o, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(o, 0, 0);
    lv_obj_set_style_pad_all(o, 0, 0);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);  // dokunus ebeveyne gitsin
    lv_obj_set_flex_flow(o, flow);
    return o;
}

lv_obj_t* card(lv_obj_t* parent) {
    lv_obj_t* o = lv_obj_create(parent);
    lv_obj_set_width(o, lv_pct(100));
    lv_obj_set_height(o, LV_SIZE_CONTENT);
    styleCard(o);
    lv_obj_set_style_pad_ver(o, 8, 0);
    lv_obj_set_style_pad_row(o, 4, 0);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(o, LV_FLEX_FLOW_COLUMN);
    return o;
}

lv_obj_t* label(lv_obj_t* parent, const char* txt, uint32_t color, const lv_font_t* font) {
    lv_obj_t* l = lv_label_create(parent);
    lv_label_set_text(l, txt);
    lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
    lv_obj_set_style_text_font(l, font, 0);
    return l;
}

// Tek satir, tasarsa "..." ile kisilir.
lv_obj_t* lineLabel(lv_obj_t* parent, const char* txt, uint32_t color, const lv_font_t* font) {
    lv_obj_t* l = label(parent, txt, color, font);
    lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
    lv_obj_set_width(l, lv_pct(100));
    return l;
}

// Iki uclu satir: sol ve sag ogeler arasi bosluk.
lv_obj_t* spreadRow(lv_obj_t* parent) {
    lv_obj_t* r = bareBox(parent, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    return r;
}

// Ondalikli sayi, dilin ayiricisiyla.
void formatNum(float v, int decimals, char* out, size_t cap) {
    snprintf(out, cap, "%.*f", decimals, static_cast<double>(v));
    i18n::localizeNumber(out);
}

void formatMl(float ml, char* out, size_t cap) {
    char n[16];
    formatNum(ml, ml < 10.0f ? 1 : 0, n, sizeof(n));
    snprintf(out, cap, "%s ml", n);
}

// Secili urunun gosterim metni: "Aquaforest  -  KH Plus New" ya da "Ozel  -  1,50 ml";
// secim yoksa false.
bool productText(ParamType t, char* out, size_t cap) {
    const int sel = settings().doseProduct(t);
    if (sel == mixn::kProductCustom) {
        char n[16];
        formatNum(settings().customMl(t), 2, n, sizeof(n));
        snprintf(out, cap, "%s  -  %s ml", tr(Str::CUSTOM), n);
        return true;
    }
    const Product* p = mixn::product(sel);
    if (!p) return false;
    snprintf(out, cap, "%s  -  %s", p->brand, p->name);
    return true;
}

bool latestOfType(ParamType t, Record& out) {
    return store().recentOfType(t, &out, 1) > 0;
}

void goToDoseCb(lv_event_t*) { open(ScreenId::Dose); }

// ---- numpad geri cagrilari ----

void tankOk(float v) {
    settings().setTankLiters(static_cast<uint16_t>(lroundf(v < 0.0f ? 0.0f : v)));
    open(ScreenId::Dose);
}

void targetOk(float v) {
    settings().setTarget(g_editParam, v);
    open(ScreenId::DoseParam);
}

void customOk(float v) {
    settings().setCustomMl(g_editParam, v);
    settings().setDoseProduct(g_editParam, v > 0.0f ? mixn::kProductCustom : mixn::kProductNone);
    open(ScreenId::DoseParam);
}

void tankTapCb(lv_event_t*) { openNumpad(tr(Str::TANK_VOLUME_NP), false, tankOk); }

void paramTapCb(lv_event_t* e) {
    g_editParam = static_cast<ParamType>(reinterpret_cast<intptr_t>(lv_event_get_user_data(e)));
    open(ScreenId::DoseParam);
}

void targetTapCb(lv_event_t*) {
    const ParamInfo& p = mixn::paramInfo(g_editParam);
    static char title[48];
    snprintf(title, sizeof(title), tr(Str::TARGET_NP_FMT), p.code, displayUnit(g_editParam));
    openNumpad(title, p.decimals > 0, targetOk);
}

// Tam genislik, iki satirli dokunulabilir satir. Soldaki sutun dondurulur
// (cagiran ust: soluk etiket, alt: deger ile doldurur); sag uca istege bagli
// deger / ok, sutunun ebeveynine (satir butonu) eklenir.
lv_obj_t* navRow(lv_obj_t* parent, lv_event_cb_t cb, void* user, bool selected = false) {
    lv_obj_t* b = lv_button_create(parent);
    lv_obj_set_width(b, lv_pct(100));
    lv_obj_set_height(b, kNavRowH);
    styleActionButton(b, kColSurface);
    lv_obj_set_style_pad_ver(b, 6, 0);
    lv_obj_set_style_pad_hor(b, 12, 0);
    lv_obj_set_style_pad_column(b, 8, 0);
    if (selected) {
        lv_obj_set_style_border_width(b, 2, 0);
        lv_obj_set_style_border_color(b, lv_color_hex(kColAccent2), 0);
    }
    lv_obj_set_flex_flow(b, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(b, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, user);

    lv_obj_t* col = bareBox(b, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_width(col, 1);  // genislik flex_grow'dan
    lv_obj_set_flex_grow(col, 1);
    lv_obj_set_style_pad_row(col, 2, 0);
    return col;
}

void rowArrow(lv_obj_t* col) {
    label(lv_obj_get_parent(col), LV_SYMBOL_RIGHT, kColFaint, fontBody());
}

// ---- urun secim ekrani ----
// 320x480'de bir parametrenin tum urunleri + Ozel tek ekrana sigiyor (5+1 satir);
// tablo buyurse icerik kaydirilir (kapasitif ekran, kaydirma rahat).

void pickProductCb(lv_event_t* e) {
    const int idx = static_cast<int>(reinterpret_cast<intptr_t>(lv_event_get_user_data(e)));
    settings().setDoseProduct(g_editParam, idx);
    open(ScreenId::DoseParam);
}

void customTapCb(lv_event_t*) {
    static char title[40];
    snprintf(title, sizeof(title), tr(Str::CUSTOM_NP_FMT), displayUnit(g_editParam));
    openNumpad(title, true, customOk);
}

void openPicker() {
    const ParamType t = g_editParam;
    const int sel = settings().doseProduct(t);

    char buf[48];
    snprintf(buf, sizeof(buf), tr(Str::ADDITIVE_FMT), mixn::paramInfo(t).code);
    lv_obj_t* c = makeScreen(buf, /*showBack=*/true, ScreenId::DoseParam);
    lv_obj_set_style_pad_row(c, kGapTight, 0);
    lv_obj_add_flag(c, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(c, LV_DIR_VER);

    for (int i = 0; i < mixn::productCount(); ++i) {
        const Product* p = mixn::product(i);
        if (!p || p->param != t) continue;
        lv_obj_t* col = navRow(c, pickProductCb,
                               reinterpret_cast<void*>(static_cast<intptr_t>(i)), i == sel);
        lineLabel(col, p->brand, kColMuted, fontLabel());
        lineLabel(col, p->name, kColText, fontBody());
        formatNum(p->mlPer100L, 2, buf, sizeof(buf));
        label(lv_obj_get_parent(col), buf, kColAccent2, fontBody());
    }

    lv_obj_t* col = navRow(c, customTapCb, nullptr, sel == mixn::kProductCustom);
    lineLabel(col, tr(Str::CUSTOM_HINT), kColMuted, fontLabel());
    lineLabel(col, tr(Str::CUSTOM), kColText, fontBody());
    if (settings().customMl(t) > 0.0f) {
        formatNum(settings().customMl(t), 2, buf, sizeof(buf));
        label(lv_obj_get_parent(col), buf, kColAccent2, fontBody());
    } else {
        label(lv_obj_get_parent(col), tr(Str::ENTER_ACTION), kColFaint, fontLabel());
    }

    // sag ustteki sayilarin anlami
    snprintf(buf, sizeof(buf), tr(Str::CUSTOM_NP_FMT), displayUnit(t));
    lv_obj_t* hint = lineLabel(c, buf, kColFaint, fontLabel());
    lv_obj_set_style_text_align(hint, LV_TEXT_ALIGN_RIGHT, 0);

    lv_screen_load_anim(lv_obj_get_parent(c), LV_SCR_LOAD_ANIM_FADE_IN, 150, 0, true);
}

void productTapCb(lv_event_t*) { openPicker(); }

}  // namespace

// uisim / test icin: urun seciciyi dogrudan ac (KH=0, Ca=1, Mg=2).
void debugOpenDosePicker(int paramIndex) {
    g_editParam = kDosable[paramIndex < 0 || paramIndex > 2 ? 0 : paramIndex];
    openPicker();
}

// ---- Dozaj: son olcum -> hedef, secili urun ve hacimle ----

lv_obj_t* buildDose() {
    // Sadece Ayarlar'dan aciliyor (P26) -> geri = Ayarlar.
    lv_obj_t* c = makeScreen(tr(Str::DOSE), /*showBack=*/true, ScreenId::Settings);
    lv_obj_set_style_pad_row(c, kGapTight, 0);

    const uint16_t tankL = settings().tankLiters();
    char buf[64];

    // Akvaryum hacmi: dokununca numpad.
    {
        lv_obj_t* col = navRow(c, tankTapCb, nullptr);
        lv_obj_set_height(lv_obj_get_parent(col), 46);
        lineLabel(col, tr(Str::TANK_VOLUME), kColMuted, fontBody());
        if (tankL > 0) {
            snprintf(buf, sizeof(buf), "%u L", static_cast<unsigned>(tankL));
            label(lv_obj_get_parent(col), buf, kColText, fontBody());
        } else {
            label(lv_obj_get_parent(col), tr(Str::ENTER_ACTION), kColFaint, fontBody());
        }
        rowArrow(col);
    }

    // Kart: ustte olcum -> hedef, altinda urun, en altta eklenecek ml ya da durum.
    // Karta dokununca o parametrenin hedef/urun ayari acilir.
    for (ParamType t : kDosable) {
        const ParamInfo& p = mixn::paramInfo(t);
        const float target = settings().target(t);
        lv_obj_t* box = card(c);
        lv_obj_add_flag(box, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_bg_color(box, lv_color_hex(kColSurface2), LV_STATE_PRESSED);
        lv_obj_add_event_cb(box, paramTapCb, LV_EVENT_CLICKED,
                            reinterpret_cast<void*>(static_cast<intptr_t>(t)));

        lv_obj_t* top = spreadRow(box);
        Record r;
        const bool hasMeas = latestOfType(t, r);
        char cur[16], tgt[16];
        displayValue(t, target, tgt, sizeof(tgt));
        if (hasMeas) {
            displayValue(t, r.value, cur, sizeof(cur));
            snprintf(buf, sizeof(buf), "%s  %s " LV_SYMBOL_RIGHT " %s %s", p.code, cur, tgt,
                     displayUnit(t));
        } else {
            snprintf(buf, sizeof(buf), tr(Str::TARGET_ONLY_FMT), p.code, tgt, displayUnit(t));
        }
        label(top, buf, kColText, fontBody());
        label(top, LV_SYMBOL_SETTINGS, kColFaint, fontBody());

        char prod[64];
        const float mlPer = settings().activeMlPer100L(t);
        const bool hasProd = productText(t, prod, sizeof(prod)) && mlPer > 0.0f;
        lineLabel(box, hasProd ? prod : tr(Str::NO_PRODUCT), hasProd ? kColMuted : kColFaint,
                  fontLabel());

        if (!hasMeas) {
            lineLabel(box, tr(Str::NO_MEASUREMENT), kColFaint, fontLabel());
        } else if (r.value >= target) {
            const bool high = mixn::paramStatus(t, r.value) == mixn::Status::High;
            lineLabel(box, tr(high ? Str::STATUS_HIGH : Str::AT_TARGET),
                      high ? kColHigh : kColIdeal, fontBody());
        } else if (!hasProd) {
            // urun satiri zaten "Urun secilmedi" diyor
        } else if (tankL == 0) {
            lineLabel(box, tr(Str::NO_TANK_VOLUME), kColFaint, fontLabel());
        } else {
            formatMl(mixn::doseMl(r.value, target, mlPer, tankL), buf, sizeof(buf));
            lineLabel(box, buf, kColAccent2, fontH2());
        }
    }

    lv_obj_t* note = label(c, tr(Str::DOSE_SPLIT_HINT), kColFaint, fontLabel());
    lv_obj_set_width(note, lv_pct(100));
    lv_label_set_long_mode(note, LV_LABEL_LONG_WRAP);

    return lv_obj_get_parent(c);
}

// ---- Tek parametre: hedef + urun ----

lv_obj_t* buildDoseParam() {
    const ParamType t = g_editParam;
    const ParamInfo& p = mixn::paramInfo(t);
    char buf[64];
    snprintf(buf, sizeof(buf), tr(Str::PARAM_SETUP_FMT), p.code);
    lv_obj_t* c = makeScreen(buf, /*showBack=*/true, ScreenId::Dose);
    lv_obj_set_style_pad_row(c, kGapTight, 0);

    label(c, i18n::paramName(t), kColMuted, fontBody());

    {
        lv_obj_t* col = navRow(c, targetTapCb, nullptr);
        lineLabel(col, tr(Str::TARGET), kColMuted, fontLabel());
        char v[16];
        displayValue(t, settings().target(t), v, sizeof(v));
        snprintf(buf, sizeof(buf), "%s %s", v, displayUnit(t));
        lineLabel(col, buf, kColAccent2, fontBody());
        rowArrow(col);
    }

    {
        lv_obj_t* col = navRow(c, productTapCb, nullptr);
        lineLabel(col, tr(Str::PRODUCT), kColMuted, fontLabel());
        char prod[64];
        const bool has = productText(t, prod, sizeof(prod));
        lineLabel(col, has ? prod : tr(Str::NOT_SELECTED), has ? kColText : kColFaint,
                  fontBody());
        rowArrow(col);
    }

    const float mlPer = settings().activeMlPer100L(t);
    if (mlPer > 0.0f) {
        char n[16];
        formatNum(mlPer, 2, n, sizeof(n));
        snprintf(buf, sizeof(buf), tr(Str::ML_PER_100L_FMT), displayUnit(t), n);
    } else {
        snprintf(buf, sizeof(buf), "%s", tr(Str::DOSE_NEEDS_PRODUCT));
    }
    lv_obj_t* info = label(c, buf, kColFaint, fontLabel());
    lv_label_set_long_mode(info, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(info, lv_pct(100));

    // Urun/hedef secildikten sonra hesaba tek dokunusla don (iki kez Geri yerine).
    lv_obj_t* spacer = bareBox(c, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_grow(spacer, 1);
    lv_obj_t* btn = lv_button_create(c);
    lv_obj_set_width(btn, lv_pct(100));
    lv_obj_set_height(btn, kRowH);
    styleActionButton(btn, kColSurface2);
    lv_obj_add_event_cb(btn, goToDoseCb, LV_EVENT_CLICKED, nullptr);
    lv_obj_t* bl = lv_label_create(btn);
    lv_label_set_text_fmt(bl, LV_SYMBOL_TINT "  %s", tr(Str::BACK_TO_DOSE));
    lv_obj_center(bl);

    return lv_obj_get_parent(c);
}

}  // namespace ui
