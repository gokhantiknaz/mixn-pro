#include <lvgl.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "hal/buzzer.h"
#include "model/dosing.h"
#include "model/parameter.h"
#include "services/settings.h"
#include "services/test_store.h"
#include "ui/theme.h"
#include "ui/ui.h"

namespace ui {

using mixn::ParamInfo;
using mixn::ParamType;

namespace {

struct EntryState {
    ParamType type = ParamType::KH;
    float value = 8.0f;
    lv_obj_t* valueLabel = nullptr;
    lv_obj_t* statusLabel = nullptr;
    lv_obj_t* doseLabel = nullptr;
};
EntryState g_e;

void openValueEntry(ParamType type);
void buildEntryScreen(bool animate);

// ---- test secim listesi ----

void pickCb(lv_event_t* e) {
    auto t = static_cast<ParamType>(reinterpret_cast<intptr_t>(lv_event_get_user_data(e)));
    openValueEntry(t);
}

// ---- ortak ----

void clampToStep(float& v) {
    const ParamInfo& p = mixn::paramInfo(g_e.type);
    if (p.step > 0.0f) v = roundf(v / p.step) * p.step;
    if (v < p.minValue) v = p.minValue;
    if (v > p.maxValue) v = p.maxValue;
}

void refreshEntry() {
    char buf[16];
    displayValue(g_e.type, g_e.value, buf, sizeof(buf));
    lv_label_set_text(g_e.valueLabel, buf);

    const mixn::Status st = mixn::paramStatus(g_e.type, g_e.value);
    const char* sym = (st == mixn::Status::Ideal) ? LV_SYMBOL_OK : LV_SYMBOL_WARNING;
    lv_label_set_text_fmt(g_e.statusLabel, "%s  %s", sym, i18n::statusName(st));
    lv_obj_set_style_text_color(g_e.statusLabel, statusColor(st), 0);

    // dozaj onerisi: KH/Ca/Mg, hacim ve urun ayarliysa, deger hedefin altindaysa
    // (hesap Dozaj ekraniyla ayni: model/dosing doseMl)
    if (g_e.doseLabel) {
        mixn::Settings& cfg = settings();
        const float ml = mixn::isDosable(g_e.type)
                             ? mixn::doseMl(g_e.value, cfg.target(g_e.type),
                                            cfg.activeMlPer100L(g_e.type), cfg.tankLiters())
                             : 0.0f;
        if (ml > 0.0f) {
            char n[16];
            snprintf(n, sizeof(n), "%.*f", ml < 10.0f ? 1 : 0, static_cast<double>(ml));
            i18n::localizeNumber(n);
            lv_label_set_text_fmt(g_e.doseLabel, tr(Str::DOSE_HINT_FMT), n);
            lv_obj_clear_flag(g_e.doseLabel, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(g_e.doseLabel, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

void bumpCb(lv_event_t* e) {
    const int dir = static_cast<int>(reinterpret_cast<intptr_t>(lv_event_get_user_data(e)));
    g_e.value += dir * mixn::paramInfo(g_e.type).step;
    clampToStep(g_e.value);
    refreshEntry();
}

// ---- numpad (buyuk sayilar icin: Ca, Mg...) ----

char g_np[12];
lv_obj_t* g_npModal = nullptr;
lv_obj_t* g_npLabel = nullptr;

void npClose() {
    if (g_npModal) {
        lv_obj_delete(g_npModal);
        g_npModal = nullptr;
        g_npLabel = nullptr;
    }
}

void npRefresh() {
    if (!g_npLabel) return;
    char shown[sizeof(g_np)];
    snprintf(shown, sizeof(shown), "%s", g_np[0] ? g_np : "0");
    i18n::localizeNumber(shown);
    lv_label_set_text(g_npLabel, shown);
}

void npKeyCb(lv_event_t* e) {
    auto* bm = static_cast<lv_obj_t*>(lv_event_get_target(e));
    uint32_t id = lv_buttonmatrix_get_selected_button(bm);
    const char* txt = lv_buttonmatrix_get_button_text(bm, id);
    if (!txt) return;

    size_t len = strlen(g_np);
    if (strcmp(txt, LV_SYMBOL_BACKSPACE) == 0) {
        if (len > 0) g_np[len - 1] = '\0';
    } else if (strcmp(txt, i18n::decimalSep()) == 0) {  // tampon hep '.'
        if (!strchr(g_np, '.') && len > 0 && len < sizeof(g_np) - 1) {
            g_np[len] = '.';
            g_np[len + 1] = '\0';
        }
    } else if (len < sizeof(g_np) - 1) {  // rakam
        g_np[len] = txt[0];
        g_np[len + 1] = '\0';
    }
    npRefresh();
}

void npOkCb(lv_event_t*) {
    if (g_np[0]) {
        g_e.value = static_cast<float>(atof(g_np));
        clampToStep(g_e.value);
    }
    npClose();
    refreshEntry();
}

void npCancelCb(lv_event_t*) { npClose(); }

void openNumpad() {
    const ParamInfo& p = mixn::paramInfo(g_e.type);
    g_np[0] = '\0';

    g_npModal = lv_obj_create(lv_screen_active());
    lv_obj_set_size(g_npModal, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(g_npModal, lv_color_hex(kColBg), 0);
    lv_obj_set_style_bg_opa(g_npModal, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(g_npModal, 0, 0);
    lv_obj_set_style_radius(g_npModal, 0, 0);
    lv_obj_set_style_pad_all(g_npModal, 10, 0);
    lv_obj_remove_flag(g_npModal, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(g_npModal, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(g_npModal, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(g_npModal, 8, 0);
    lv_obj_move_foreground(g_npModal);

    lv_obj_t* title = lv_label_create(g_npModal);
    lv_label_set_text_fmt(title, "%s  (%s)", i18n::paramName(g_e.type), mixn::unitLabel(p.unit));
    lv_obj_set_style_text_color(title, lv_color_hex(kColMuted), 0);

    g_npLabel = lv_label_create(g_npModal);
    lv_label_set_text(g_npLabel, "0");
    lv_obj_set_style_text_font(g_npLabel, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(g_npLabel, lv_color_hex(kColText), 0);

    static const char* kMap[] = {"7", "8", "9", "\n",
                                 "4", "5", "6", "\n",
                                 "1", "2", "3", "\n",
                                 ".", "0", LV_SYMBOL_BACKSPACE, ""};
    kMap[12] = i18n::decimalSep();  // "," (tr/de) ya da "."
    lv_obj_t* bm = lv_buttonmatrix_create(g_npModal);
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
    if (p.decimals == 0) {
        lv_buttonmatrix_set_button_ctrl(bm, 9, LV_BUTTONMATRIX_CTRL_DISABLED);  // "."
    }
    lv_obj_add_event_cb(bm, npKeyCb, LV_EVENT_VALUE_CHANGED, nullptr);

    lv_obj_t* actions = lv_obj_create(g_npModal);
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
    lv_obj_add_event_cb(cancel, npCancelCb, LV_EVENT_CLICKED, nullptr);
    lv_obj_t* cl = lv_label_create(cancel);
    lv_label_set_text(cl, tr(Str::CANCEL));
    lv_obj_center(cl);

    lv_obj_t* ok = lv_button_create(actions);
    lv_obj_set_height(ok, 44);
    lv_obj_set_flex_grow(ok, 1);
    styleActionButton(ok, kColAccent2);
    lv_obj_add_event_cb(ok, npOkCb, LV_EVENT_CLICKED, nullptr);
    lv_obj_t* ol = lv_label_create(ok);
    lv_label_set_text(ol, tr(Str::OK));
    lv_obj_center(ol);
}

void valueTapCb(lv_event_t*) { openNumpad(); }

void debugNumpadImpl() {
    if (g_e.valueLabel) openNumpad();
}

// ---- kaydetme ----

lv_obj_t* g_savedOverlay = nullptr;

void savedTimerCb(lv_timer_t*) {
    if (g_savedOverlay) {
        lv_obj_delete(g_savedOverlay);
        g_savedOverlay = nullptr;
    }
    open(ScreenId::Home);
}

// "Kaydedildi" onayi AYRI BIR EKRAN degil, mevcut ekranin uzerine katman
// (numpad modaliyla ayni desen). Ayri ekran + 900ms sonra bir yenisi daha
// yuklenmesi (art arda iki ekran degisimi) LVGL'in ic durumunu bozup
// Kaydet sonrasi kilitlenmeye yol aciyordu (donanimda dogrulandi, 15.09).
void showSaved() {
    g_savedOverlay = lv_obj_create(lv_screen_active());
    lv_obj_set_size(g_savedOverlay, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(g_savedOverlay, lv_color_hex(kColBg), 0);
    lv_obj_set_style_bg_opa(g_savedOverlay, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(g_savedOverlay, 0, 0);
    lv_obj_set_style_radius(g_savedOverlay, 0, 0);
    lv_obj_remove_flag(g_savedOverlay, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_move_foreground(g_savedOverlay);

    lv_obj_t* ok = lv_label_create(g_savedOverlay);
    lv_label_set_text(ok, LV_SYMBOL_OK);
    lv_obj_set_style_text_color(ok, lv_color_hex(kColIdeal), 0);
    lv_obj_set_style_text_font(ok, &lv_font_montserrat_42, 0);
    lv_obj_align(ok, LV_ALIGN_CENTER, 0, -16);

    lv_obj_t* lbl = lv_label_create(g_savedOverlay);
    lv_label_set_text(lbl, tr(Str::SAVED));
    lv_obj_set_style_text_color(lbl, lv_color_hex(kColText), 0);
    lv_obj_set_style_text_font(lbl, &mixn_font_18, 0);
    lv_obj_align(lbl, LV_ALIGN_CENTER, 0, 28);

    lv_timer_t* t = lv_timer_create(savedTimerCb, 900, nullptr);
    lv_timer_set_repeat_count(t, 1);
}

void saveCb(lv_event_t*) {
    store().add(g_e.type, g_e.value, nowTs());
    hal::buzzerBeep(1800, 70);
    showSaved();
}

lv_obj_t* makeBump(lv_obj_t* parent, const char* sym, int dir) {
    lv_obj_t* b = lv_button_create(parent);
    lv_obj_set_size(b, 88, 56);
    styleActionButton(b, kColSurface2);
    lv_obj_set_style_text_font(b, fontH1(), 0);
    lv_obj_add_event_cb(b, bumpCb, LV_EVENT_CLICKED,
                        reinterpret_cast<void*>(static_cast<intptr_t>(dir)));
    lv_obj_add_event_cb(b, bumpCb, LV_EVENT_LONG_PRESSED_REPEAT,
                        reinterpret_cast<void*>(static_cast<intptr_t>(dir)));
    lv_obj_t* l = lv_label_create(b);
    lv_label_set_text(l, sym);
    lv_obj_center(l);
    return b;
}

void buildEntryScreen(bool animate) {
    g_npModal = nullptr;  // eski ekran silindi
    g_npLabel = nullptr;
    const ParamInfo& p = mixn::paramInfo(g_e.type);

    lv_obj_t* c = makeScreen(p.code, /*showBack=*/true, ScreenId::NewTest);
    lv_obj_set_flex_align(c, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(c, kGapTight, 0);

    lv_obj_t* name = lv_label_create(c);
    lv_label_set_text(name, i18n::paramName(g_e.type));
    lv_obj_set_style_text_color(name, lv_color_hex(kColMuted), 0);
    lv_obj_set_style_text_font(name, fontLabel(), 0);

    // deger kutusu: dokununca numpad
    lv_obj_t* valueBtn = lv_button_create(c);
    lv_obj_set_size(valueBtn, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_color(valueBtn, lv_color_hex(kColSurface), 0);
    lv_obj_set_style_bg_color(valueBtn, lv_color_hex(kColSurface2), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(valueBtn, LV_OPA_COVER, 0);
    lv_obj_set_style_shadow_width(valueBtn, 0, 0);
    lv_obj_set_style_border_width(valueBtn, 1, 0);
    lv_obj_set_style_border_color(valueBtn, lv_color_hex(kColLine), 0);
    lv_obj_set_style_radius(valueBtn, kRadius, 0);
    lv_obj_set_style_pad_ver(valueBtn, 4, 0);
    lv_obj_set_flex_flow(valueBtn, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(valueBtn, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_add_event_cb(valueBtn, valueTapCb, LV_EVENT_CLICKED, nullptr);

    g_e.valueLabel = lv_label_create(valueBtn);
    lv_obj_set_style_text_font(g_e.valueLabel, fontDisplay(), 0);
    lv_obj_set_style_text_color(g_e.valueLabel, lv_color_hex(kColText), 0);

    lv_obj_t* unit = lv_label_create(valueBtn);
    lv_label_set_text(unit, mixn::unitLabel(p.unit));
    lv_obj_set_style_text_color(unit, lv_color_hex(kColMuted), 0);
    lv_obj_set_style_text_font(unit, fontLabel(), 0);

    g_e.statusLabel = lv_label_create(c);
    lv_obj_set_style_text_font(g_e.statusLabel, fontH2(), 0);

    g_e.doseLabel = lv_label_create(c);
    lv_obj_set_style_text_font(g_e.doseLabel, fontLabel(), 0);
    lv_obj_set_style_text_color(g_e.doseLabel, lv_color_hex(kColAccent2), 0);
    lv_obj_add_flag(g_e.doseLabel, LV_OBJ_FLAG_HIDDEN);

    // ideal aralik ipucu
    char lo[16], hi[16];
    displayValue(g_e.type, p.idealLow, lo, sizeof(lo));
    displayValue(g_e.type, p.idealHigh, hi, sizeof(hi));
    lv_obj_t* hint = lv_label_create(c);
    lv_label_set_text_fmt(hint, tr(Str::IDEAL_HINT_FMT), lo, hi, mixn::unitLabel(p.unit));
    lv_obj_set_style_text_color(hint, lv_color_hex(kColFaint), 0);
    lv_obj_set_style_text_font(hint, fontLabel(), 0);

    lv_obj_t* row = lv_obj_create(c);
    lv_obj_set_size(row, lv_pct(100), 56);
    lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row, 0, 0);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
    makeBump(row, "-", -1);
    makeBump(row, "+", +1);

    lv_obj_t* save = lv_button_create(c);
    lv_obj_set_width(save, lv_pct(100));
    lv_obj_set_height(save, 52);
    stylePrimaryButton(save);
    lv_obj_add_event_cb(save, saveCb, LV_EVENT_CLICKED, nullptr);
    lv_obj_t* sl = lv_label_create(save);
    lv_label_set_text_fmt(sl, LV_SYMBOL_SAVE "  %s", tr(Str::SAVE));
    lv_obj_center(sl);

    refreshEntry();

    lv_obj_t* scr = lv_obj_get_parent(c);
    if (animate) {
        lv_screen_load_anim(scr, LV_SCR_LOAD_ANIM_FADE_IN, 150, 0, true);
    } else {
        lv_screen_load(scr);
    }
}

void openValueEntry(ParamType type) {
    g_e = EntryState{};
    g_e.type = type;
    g_e.value = mixn::paramInfo(type).defaultValue;
    buildEntryScreen(/*animate=*/true);
}

}  // namespace

// MIXN_TOUR / testler icin: parametre indeksiyle dogrudan deger giris ekrani.
void debugOpenEntry(int paramIndex) {
    const int n = static_cast<int>(ParamType::COUNT);
    if (paramIndex < 0 || paramIndex >= n) paramIndex = 0;
    openValueEntry(static_cast<ParamType>(paramIndex));
}

void debugOpenNumpad() { debugNumpadImpl(); }

lv_obj_t* buildNewTest() {
    lv_obj_t* c = makeScreen(tr(Str::NEW_TEST), /*showBack=*/true);

    for (int i = 0; i < static_cast<int>(ParamType::COUNT); ++i) {
        const auto t = static_cast<ParamType>(i);
        const ParamInfo& p = mixn::paramInfo(t);

        lv_obj_t* btn = lv_button_create(c);
        lv_obj_set_width(btn, lv_pct(100));
        lv_obj_set_height(btn, 44);
        styleActionButton(btn, kColSurface);
        lv_obj_add_event_cb(btn, pickCb, LV_EVENT_CLICKED,
                            reinterpret_cast<void*>(static_cast<intptr_t>(t)));

        lv_obj_t* lbl = lv_label_create(btn);
        lv_label_set_text_fmt(lbl, "%s  -  %s", p.code, i18n::paramName(t));
        lv_obj_set_style_text_font(lbl, &mixn_font_16, 0);
        lv_obj_center(lbl);
    }

    return lv_obj_get_parent(c);
}

}  // namespace ui
