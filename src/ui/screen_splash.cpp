// Acilis animasyonu - MixN marka ekrani.
// ui::init() sonunda calisir, kSplashMs sonunda `next` ekranina gecer.
// Kaynak: ../mixn v1 (240x320); olculer 320x480'e buyutuldu, alt baslik dile gore.
// Motif: ic ice ters donen iki halka = karistiricinin olusturdugu girdap.
// Ekrana dokunmak animasyonu atlar.
#include <lvgl.h>

#include "ui/theme.h"
#include "ui/ui.h"

namespace ui {

namespace {

// ---- zaman cizelgesi (ms) - hepsi kSplashMs icine sigar ----
constexpr uint32_t kSpinAt = 100;                  // halkalar belirir, motor kalkar
constexpr uint32_t kSpinMs = kSplashMs - kSpinAt;  // ekran kararana dek doner
constexpr uint32_t kKickMs = 1200;                 // durgunluktan tam devre
constexpr uint32_t kWordAt = 600;   // harfler ortaya toplanir (kick oturduktan sonra)
constexpr uint32_t kTagAt  = 1050;  // alt baslik
constexpr uint32_t kBarAt  = 1250;  // ilerleme cizgisi
constexpr uint32_t kVerAt  = 1600;  // surum

// ---- girdap devri ----
// Tepe hiz ~700 derece/sn ile sinirli: ESP32 + SPI ekran ~30 fps yeniliyor,
// bunun ustunde yay her karede neredeyse kendi boyu kadar atliyor ve donus
// yerine stroboskop gibi gorunuyor.
constexpr int32_t kOuterTurn = 720;   // toplam derece (2 tur)
constexpr int32_t kInnerTurn = -780;  // ters yon, biraz daha hizli

// Yay izi: dururken kisa guduk, hizlandikca uzayan iz. Devir dusuk
// tutuldugu icin gerilme de olculu - yoksa iz hizdan kopuk gorunuyor.
constexpr int32_t kOuterSpanFrom = 30, kOuterSpanTo = 56;
constexpr int32_t kInnerSpanFrom = 18, kInnerSpanTo = 36;

constexpr int32_t kBarW = 160;   // ilerleme cizgisi tam genislik
constexpr int32_t kLetterFrom = 18;  // harfler bu araliktan baslar
constexpr int32_t kLetterTo   = 2;   // ...ve buraya toplanir

bool g_done = false;
ScreenId g_next = ScreenId::Home;
constexpr int32_t kCenterY = -40;  // girdap + marka merkezi (ekran ortasinin biraz ustu)

// ---- animasyon yardimcilari (lv_anim_exec_xcb_t imzasi) ----
void aOpa(void* o, int32_t v) {
    lv_obj_set_style_opa(static_cast<lv_obj_t*>(o), static_cast<lv_opa_t>(v), 0);
}
void aRotation(void* o, int32_t v) {
    // Ters donen halka negatif deger uretir; lv_arc negatif aciyi sevmiyor,
    // o yuzden her zaman 0..359 araligina tasi.
    lv_arc_set_rotation(static_cast<lv_obj_t*>(o), ((v % 360) + 360) % 360);
}
void aLetterSpace(void* o, int32_t v) {
    lv_obj_set_style_text_letter_space(static_cast<lv_obj_t*>(o), v, 0);
}
void aTranslateY(void* o, int32_t v) {
    lv_obj_set_style_translate_y(static_cast<lv_obj_t*>(o), v, 0);
}
void aWidth(void* o, int32_t v) { lv_obj_set_width(static_cast<lv_obj_t*>(o), v); }
void aSpan(void* o, int32_t v) {
    // Baslangic hep 0; konumu lv_arc_set_rotation tasiyor, bu sadece izin boyu.
    lv_arc_set_angles(static_cast<lv_obj_t*>(o), 0, v);
}

// "Kick start" egrisi: ilk dilimde durgunluktan tam devre kuadratik hizlanma,
// kalaninda o devirde sabit donus. Tek animasyon, cunku ayni nesne+exec_cb ile
// ikinci bir lv_anim baslatmak birincisini siler.
//
// p = hizlanma sure orani, q = o surede alinan yol orani. Kirilma noktasinda
// iki parcanin hizi esit olsun istiyoruz:  2q/p = (1-q)/(1-p)  ->  q = p/(2-p).
// Boylece gecis gorunmuyor, kick dogrudan seyir devrine akiyor.
int32_t kickPath(const lv_anim_t* a) {
    const int32_t dur = a->duration > 0 ? a->duration : 1;
    if (a->act_time >= dur) return a->end_value;

    int32_t t = a->act_time > 0 ? (a->act_time * 1000) / dur : 0;  // 0..1000
    const int32_t p = static_cast<int32_t>((kKickMs * 1000) / kSpinMs);
    const int32_t q = (p * 1000) / (2000 - p);

    int32_t f = (t < p) ? (q * t / p) * t / p          // q * (t/p)^2
                        : q + (2 * q * (t - p)) / p;   // sabit hiz 2q/p
    if (f > 1000) f = 1000;

    const int32_t span = a->end_value - a->start_value;
    return a->start_value + static_cast<int32_t>(static_cast<int64_t>(span) * f / 1000);
}

// Gecikmeli animasyon: LVGL gecikme boyunca baslangic degerini UYGULAMAZ,
// o yuzden cagiran taraf nesneyi zaten baslangic durumunda kurmali.
void animate(lv_obj_t* target, lv_anim_exec_xcb_t cb, int32_t from, int32_t to,
             uint32_t dur, uint32_t delay, lv_anim_path_cb_t path) {
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, target);
    lv_anim_set_exec_cb(&a, cb);
    lv_anim_set_values(&a, from, to);
    lv_anim_set_duration(&a, dur);
    lv_anim_set_delay(&a, delay);
    lv_anim_set_path_cb(&a, path);
    lv_anim_start(&a);
}

// Donen halka. track=true ise arkada sabit soluk bir kilavuz halka birakir.
lv_obj_t* makeRing(lv_obj_t* parent, int size, int yOfs, uint32_t color, int width,
                   int32_t span, bool track) {
    lv_obj_t* a = lv_arc_create(parent);
    lv_obj_set_size(a, size, size);
    lv_obj_align(a, LV_ALIGN_CENTER, 0, yOfs);
    lv_obj_remove_flag(a, LV_OBJ_FLAG_CLICKABLE);  // dokunus ekrana (atla) gitsin
    lv_obj_remove_style(a, nullptr, LV_PART_KNOB);  // tutamak cizilmesin

    lv_arc_set_mode(a, LV_ARC_MODE_NORMAL);
    lv_arc_set_bg_angles(a, 0, 360);
    lv_arc_set_angles(a, 0, span);

    lv_obj_set_style_bg_opa(a, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_border_width(a, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(a, 0, LV_PART_MAIN);
    lv_obj_set_style_arc_width(a, width, LV_PART_MAIN);
    lv_obj_set_style_arc_color(a, lv_color_hex(kColLine), LV_PART_MAIN);
    lv_obj_set_style_arc_opa(a, track ? LV_OPA_30 : LV_OPA_TRANSP, LV_PART_MAIN);

    lv_obj_set_style_arc_width(a, width, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(a, lv_color_hex(color), LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(a, true, LV_PART_INDICATOR);

    lv_obj_set_style_opa(a, LV_OPA_TRANSP, 0);  // baslangic: gorunmez
    return a;
}

void finish() {
    if (g_done) return;
    g_done = true;
    open(g_next);
}

void doneCb(lv_timer_t*) { finish(); }
void skipCb(lv_event_t*) { finish(); }

}  // namespace

void splashShow(ScreenId next) {
    g_done = false;
    g_next = next;

    lv_obj_t* scr = lv_obj_create(nullptr);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_pad_all(scr, 0, 0);
    lv_obj_set_style_border_width(scr, 0, 0);
    // ust taraftan gelen hafif ortam isigi
    lv_obj_set_style_bg_color(scr, lv_color_hex(kColHeader), 0);
    lv_obj_set_style_bg_grad_color(scr, lv_color_hex(kColBg), 0);
    lv_obj_set_style_bg_grad_dir(scr, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_add_event_cb(scr, skipCb, LV_EVENT_CLICKED, nullptr);

    // ---- girdap: ters yonde donen iki halka ----
    lv_obj_t* outer = makeRing(scr, 230, kCenterY, kColAccent2, 4, kOuterSpanFrom,
                               /*track=*/true);
    lv_obj_t* inner = makeRing(scr, 188, kCenterY, kColPrimary, 3, kInnerSpanFrom,
                               /*track=*/false);

    animate(outer, aOpa, LV_OPA_TRANSP, LV_OPA_COVER, 350, kSpinAt,
            lv_anim_path_linear);
    animate(inner, aOpa, LV_OPA_TRANSP, LV_OPA_COVER, 350, kSpinAt + 80,
            lv_anim_path_linear);

    // Kalkis + seyir tek egride; ekran kararirken halkalar hala donuyor.
    animate(outer, aRotation, 0, kOuterTurn, kSpinMs, kSpinAt, kickPath);
    animate(inner, aRotation, 0, kInnerTurn, kSpinMs, kSpinAt, kickPath);

    // Iz, sadece kalkis boyunca uzar - hizlandigi okunsun diye.
    animate(outer, aSpan, kOuterSpanFrom, kOuterSpanTo, kKickMs, kSpinAt,
            lv_anim_path_ease_in);
    animate(inner, aSpan, kInnerSpanFrom, kInnerSpanTo, kKickMs, kSpinAt,
            lv_anim_path_ease_in);

    // ---- marka: harfler disaridan ortaya toplanir ----
    lv_obj_t* word = lv_label_create(scr);
    lv_label_set_text(word, "MixN");
    lv_obj_set_style_text_font(word, fontDisplay(), 0);
    lv_obj_set_style_text_color(word, lv_color_hex(kColText), 0);
    lv_obj_set_style_text_letter_space(word, kLetterFrom, 0);
    lv_obj_set_style_opa(word, LV_OPA_TRANSP, 0);
    lv_obj_align(word, LV_ALIGN_CENTER, 0, kCenterY);

    animate(word, aOpa, LV_OPA_TRANSP, LV_OPA_COVER, 500, kWordAt,
            lv_anim_path_linear);
    animate(word, aLetterSpace, kLetterFrom, kLetterTo, 700, kWordAt,
            lv_anim_path_ease_out);

    // ---- alt baslik: asagidan yukari suzulur ----
    lv_obj_t* tag = lv_label_create(scr);
    lv_label_set_text(tag, tr(Str::ABOUT_SUBTITLE));
    lv_obj_set_style_text_font(tag, fontBody(), 0);
    lv_obj_set_style_text_color(tag, lv_color_hex(kColMuted), 0);
    lv_obj_set_style_opa(tag, LV_OPA_TRANSP, 0);
    lv_obj_set_style_translate_y(tag, 10, 0);
    lv_obj_align(tag, LV_ALIGN_CENTER, 0, kCenterY + 150);

    animate(tag, aOpa, LV_OPA_TRANSP, LV_OPA_COVER, 400, kTagAt, lv_anim_path_linear);
    animate(tag, aTranslateY, 10, 0, 400, kTagAt, lv_anim_path_ease_out);

    // ---- ilerleme cizgisi: ortadan disa acilir ----
    lv_obj_t* bar = lv_obj_create(scr);
    lv_obj_remove_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(bar, 0, 2);
    lv_obj_align(bar, LV_ALIGN_CENTER, 0, kCenterY + 180);
    lv_obj_set_style_bg_color(bar, lv_color_hex(kColAccent2), 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(bar, 0, 0);
    lv_obj_set_style_pad_all(bar, 0, 0);
    lv_obj_set_style_radius(bar, 1, 0);

    animate(bar, aWidth, 0, kBarW, 900, kBarAt, lv_anim_path_ease_in_out);

    // ---- surum ----
    lv_obj_t* ver = lv_label_create(scr);
    lv_label_set_text(ver, "v0.1.0");
    lv_obj_set_style_text_font(ver, fontLabel(), 0);
    lv_obj_set_style_text_color(ver, lv_color_hex(kColFaint), 0);
    lv_obj_set_style_opa(ver, LV_OPA_TRANSP, 0);
    lv_obj_align(ver, LV_ALIGN_BOTTOM_MID, 0, -20);

    animate(ver, aOpa, LV_OPA_TRANSP, LV_OPA_COVER, 300, kVerAt, lv_anim_path_linear);

    lv_screen_load(scr);

    // Tek atislik: fire sonrasi LVGL timer'i kendisi siler.
    // Ekran silinince uzerindeki animasyonlari LVGL zaten temizler.
    lv_timer_t* t = lv_timer_create(doneCb, kSplashMs, nullptr);
    lv_timer_set_repeat_count(t, 1);
}

}  // namespace ui
