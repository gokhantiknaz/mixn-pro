#include <lvgl.h>

#include "services/settings.h"
#include "services/stir.h"
#include "ui/theme.h"
#include "ui/ui.h"

namespace ui {

namespace {

lv_obj_t* g_status = nullptr;
lv_obj_t* g_spinner = nullptr;
lv_obj_t* g_countdown = nullptr;
lv_obj_t* g_toggle = nullptr;
lv_obj_t* g_toggleLbl = nullptr;
lv_obj_t* g_speedLbl = nullptr;
lv_obj_t* g_speedSlider = nullptr;
lv_timer_t* g_refresh = nullptr;
bool g_wasSpinning = false;

void syncUi() {
    mixn::StirController& s = stir();
    const bool run = s.isOn();
    const bool locked = s.isLocked();

    if (locked) {
        lv_label_set_text(g_toggleLbl, tr(Str::BATTERY_LOW));
        lv_obj_set_style_bg_color(g_toggle, lv_color_hex(kColSurface2), 0);
        lv_obj_add_state(g_toggle, LV_STATE_DISABLED);
    } else {
        lv_obj_clear_state(g_toggle, LV_STATE_DISABLED);
        lv_label_set_text(g_toggleLbl, tr(run ? Str::STOP : Str::START));
        lv_obj_set_style_bg_color(g_toggle,
                                  lv_color_hex(run ? 0xB23A3A : kColAccent2), 0);
    }

    const bool spinning = s.isSpinning();
    if (spinning) {
        char p[12];
        formatPercent(s.speed(), p, sizeof(p));
        lv_label_set_text_fmt(g_status, "%s  %s", tr(Str::STIR_RUNNING), p);
        lv_obj_set_style_text_color(g_status, lv_color_hex(kColAccent2), 0);
    } else {
        lv_label_set_text(g_status, tr(Str::STIR_STOPPED));
        lv_obj_set_style_text_color(g_status, lv_color_hex(kColMuted), 0);
    }

    // Geri sayim spinner'in ortasinda - donen halka sayiyi cerceveliyor.
    // Yukari yuvarla: 120 ile baslasin, 0'a ancak gercekten bitince insin.
    if (g_countdown) {
        const uint32_t left = s.remainingMs();
        if (spinning && left > 0) {
            lv_label_set_text_fmt(g_countdown, "%u",
                                  static_cast<unsigned>((left + 999) / 1000));
            lv_obj_remove_flag(g_countdown, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(g_countdown, LV_OBJ_FLAG_HIDDEN);
        }
    }

    // Spinner HER ZAMAN gorunur kalir (gizlenip-gosterilmesi Baslat/Durdur
    // butonunun yukari-asagi kaymasina sebep oluyordu - 15.09). Sadece
    // donme animasyonu durum degisince baslatilir/durdurulur; her syncUi()
    // cagrisinda yeniden baslatmiyoruz, yoksa donerken 500ms'de bir sicrar.
    if (spinning != g_wasSpinning) {
        g_wasSpinning = spinning;
        if (spinning) {
            lv_obj_set_style_arc_color(g_spinner, lv_color_hex(kColAccent2), LV_PART_INDICATOR);
            lv_spinner_set_anim_params(g_spinner, 1000, 200);
        } else {
            lv_anim_delete(g_spinner, nullptr);  // oldugu acida sabit kalir
            lv_obj_set_style_arc_color(g_spinner, lv_color_hex(kColSurface2), LV_PART_INDICATOR);
        }
    }
}

void refreshCb(lv_timer_t*) { syncUi(); }

void screenDeletedCb(lv_event_t* e) {
    auto* t = static_cast<lv_timer_t*>(lv_event_get_user_data(e));
    if (t) lv_timer_delete(t);
    if (t == g_refresh) g_refresh = nullptr;
}

void toggleCb(lv_event_t*) {
    stir().toggle();
    syncUi();
}

void quickRunCb(lv_event_t*) {
    stir().startTimed(mixn::StirController::kQuickRunMs);
    syncUi();
}

void setSpeedLabel(int v) {
    if (!g_speedLbl) return;
    char p[12];
    formatPercent(v, p, sizeof(p));
    lv_label_set_text(g_speedLbl, p);
}

void speedCb(lv_event_t* e) {
    auto* sl = static_cast<lv_obj_t*>(lv_event_get_target(e));
    int v = lv_slider_get_value(sl);
    stir().setSpeed(static_cast<uint8_t>(v));
    setSpeedLabel(v);
    syncUi();
}

// Surukleme bitince kaydet (her adimda NVS'e yazmasin).
void speedReleasedCb(lv_event_t*) { settings().setStirSpeed(stir().speed()); }

void speedStepCb(lv_event_t* e) {
    const int dir = static_cast<int>(reinterpret_cast<intptr_t>(lv_event_get_user_data(e)));
    int v = static_cast<int>(stir().speed()) + dir * 5;
    if (v < 0) v = 0;
    if (v > 100) v = 100;
    stir().setSpeed(static_cast<uint8_t>(v));
    settings().setStirSpeed(static_cast<uint8_t>(v));
    if (g_speedSlider) lv_slider_set_value(g_speedSlider, v, LV_ANIM_OFF);
    setSpeedLabel(v);
    syncUi();
}

lv_obj_t* makeSpeedStep(lv_obj_t* parent, const char* sym, int dir) {
    lv_obj_t* b = lv_button_create(parent);
    // 56x48 govde + 8 px gorunmez pay. LVGL cocugun payini ancak dokunus ust
    // kutunun (sliderRow) icindeyse sayar -> satira dikey bosluk verildi (asagida).
    // (../mixn v1'de 32x32 kucuk bulundu; 48x40 de kartta iska geciyordu.)
    lv_obj_set_size(b, 56, 48);
    lv_obj_set_ext_click_area(b, 8);
    styleActionButton(b, kColSurface2);
    lv_obj_set_style_text_font(b, fontH2(), 0);
    lv_obj_add_event_cb(b, speedStepCb, LV_EVENT_CLICKED,
                        reinterpret_cast<void*>(static_cast<intptr_t>(dir)));
    lv_obj_add_event_cb(b, speedStepCb, LV_EVENT_LONG_PRESSED_REPEAT,
                        reinterpret_cast<void*>(static_cast<intptr_t>(dir)));
    lv_obj_t* l = lv_label_create(b);
    lv_label_set_text(l, sym);
    lv_obj_center(l);
    return b;
}

}  // namespace

lv_obj_t* buildStir() {
    g_status = g_spinner = g_toggle = g_toggleLbl = g_speedLbl = nullptr;
    g_countdown = nullptr;
    g_speedSlider = nullptr;
    g_refresh = nullptr;
    // true baslatiyoruz: spinner asagida donuyor halde olusturuluyor,
    // syncUi() gercek durum farkliysa (calismiyorsa) onu durduracak.
    g_wasSpinning = true;

    mixn::StirController& s = stir();

    lv_obj_t* c = makeScreen(tr(Str::STIRRER), /*showBack=*/true);
    lv_obj_set_flex_align(c, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(c, 10, 0);

    // --- durum ---
    g_spinner = lv_spinner_create(c);
    lv_spinner_set_anim_params(g_spinner, 1000, 200);
    lv_obj_set_size(g_spinner, 96, 96);
    lv_obj_set_style_arc_width(g_spinner, 8, LV_PART_MAIN);
    lv_obj_set_style_arc_width(g_spinner, 8, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(g_spinner, lv_color_hex(kColSurface2), LV_PART_MAIN);
    lv_obj_set_style_arc_color(g_spinner, lv_color_hex(kColAccent2), LV_PART_INDICATOR);

    // geri sayim (sn) halkanin ortasinda; elle baslatmada 180'den, "2 dk"da 120'den
    g_countdown = lv_label_create(g_spinner);
    lv_label_set_text(g_countdown, "");
    lv_obj_set_style_text_font(g_countdown, fontH1(), 0);
    lv_obj_set_style_text_color(g_countdown, lv_color_hex(kColText), 0);
    lv_obj_add_flag(g_countdown, LV_OBJ_FLAG_HIDDEN);
    lv_obj_center(g_countdown);

    g_status = lv_label_create(c);
    lv_obj_set_style_text_font(g_status, &mixn_font_20, 0);

    // --- hiz ---
    lv_obj_t* speedBox = lv_obj_create(c);
    lv_obj_set_width(speedBox, lv_pct(100));
    lv_obj_set_height(speedBox, LV_SIZE_CONTENT);
    styleCard(speedBox);
    lv_obj_remove_flag(speedBox, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(speedBox, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(speedBox, 8, 0);

    lv_obj_t* srow = lv_obj_create(speedBox);
    lv_obj_set_width(srow, lv_pct(100));
    lv_obj_set_height(srow, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(srow, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(srow, 0, 0);
    lv_obj_set_style_pad_all(srow, 0, 0);
    lv_obj_remove_flag(srow, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(srow, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(srow, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_t* st = lv_label_create(srow);
    lv_label_set_text(st, tr(Str::SPEED));
    lv_obj_set_style_text_color(st, lv_color_hex(kColText), 0);
    lv_obj_set_style_text_font(st, &mixn_font_16, 0);
    g_speedLbl = lv_label_create(srow);
    setSpeedLabel(s.speed());
    lv_obj_set_style_text_color(g_speedLbl, lv_color_hex(kColMuted), 0);

    lv_obj_t* sliderRow = lv_obj_create(speedBox);
    lv_obj_set_width(sliderRow, lv_pct(100));
    lv_obj_set_height(sliderRow, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(sliderRow, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(sliderRow, 0, 0);
    lv_obj_set_style_pad_hor(sliderRow, 0, 0);
    lv_obj_set_style_pad_ver(sliderRow, 8, 0);  // butonlarin dikey dokunma payi bu alanda
    lv_obj_remove_flag(sliderRow, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(sliderRow, LV_FLEX_FLOW_ROW);
    // [-] [cubuk] [+] ortada bir grup; cubuk kart boyunca uzamasin (kisa ve ince).
    lv_obj_set_flex_align(sliderRow, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    // Topuz 0/100'de cubugun ~9 px disina tasar; aralik + kucuk topuz payi
    // kaydiricinin "-"/"+" uzerine dokunmayi calmasini engeller.
    lv_obj_set_style_pad_column(sliderRow, 16, 0);

    makeSpeedStep(sliderRow, "-", -1);

    g_speedSlider = lv_slider_create(sliderRow);
    lv_obj_set_size(g_speedSlider, 120, 8);
    lv_obj_set_ext_click_area(g_speedSlider, 4);  // varsayilan LV_DPX(8) "-"ye tasiyordu
    lv_slider_set_range(g_speedSlider, 0, 100);
    lv_slider_set_value(g_speedSlider, s.speed(), LV_ANIM_OFF);
    lv_obj_set_style_bg_color(g_speedSlider, lv_color_hex(kColAccent), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(g_speedSlider, lv_color_hex(kColAccent2), LV_PART_KNOB);
    lv_obj_add_event_cb(g_speedSlider, speedCb, LV_EVENT_VALUE_CHANGED, nullptr);
    lv_obj_add_event_cb(g_speedSlider, speedReleasedCb, LV_EVENT_RELEASED, nullptr);

    makeSpeedStep(sliderRow, "+", 1);

    // --- baslat / durdur ---
    g_toggle = lv_button_create(c);
    lv_obj_set_width(g_toggle, lv_pct(100));
    lv_obj_set_height(g_toggle, 46);
    styleActionButton(g_toggle, kColAccent2);
    lv_obj_add_event_cb(g_toggle, toggleCb, LV_EVENT_CLICKED, nullptr);
    g_toggleLbl = lv_label_create(g_toggle);
    lv_obj_set_style_text_font(g_toggleLbl, &mixn_font_18, 0);
    lv_obj_center(g_toggleLbl);

    // --- 2 dk hizli calistir ---
    lv_obj_t* quickBtn = lv_button_create(c);
    lv_obj_set_width(quickBtn, lv_pct(100));
    lv_obj_set_height(quickBtn, 40);
    styleActionButton(quickBtn, kColSurface2);
    lv_obj_add_event_cb(quickBtn, quickRunCb, LV_EVENT_CLICKED, nullptr);
    lv_obj_t* quickLbl = lv_label_create(quickBtn);
    lv_label_set_text_fmt(quickLbl, LV_SYMBOL_PLAY "  %s", tr(Str::QUICK_RUN));
    lv_obj_set_style_text_font(quickLbl, fontBody(), 0);
    lv_obj_center(quickLbl);

    lv_obj_t* hint = lv_label_create(c);
    lv_label_set_text(hint, tr(Str::AUTO_OFF_HINT));
    lv_obj_set_style_text_color(hint, lv_color_hex(kColFaint), 0);
    lv_obj_set_style_text_font(hint, fontLabel(), 0);

    lv_obj_t* scr = lv_obj_get_parent(c);
    g_refresh = lv_timer_create(refreshCb, 500, nullptr);
    lv_obj_add_event_cb(scr, screenDeletedCb, LV_EVENT_DELETE, g_refresh);

    syncUi();
    return scr;
}

}  // namespace ui
