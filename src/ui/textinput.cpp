// Metin girisi: mevcut ekranin uzerinde tam ekran katman (WiFi sifresi, AquaWiz hesabi).
// 320x480 dikey (P28): ustte baslik, metin kutusu, [goz][Iptal][Tamam]; altta 5 sirali
// klavye (rakamlar her modda ustte; abc / ABC / 1#). 10 tus / sira -> ~28 x 44 px tus.
#include <lvgl.h>
#include <string.h>

#include "ui/theme.h"
#include "ui/ui.h"

namespace ui {

namespace {

lv_obj_t* g_modal = nullptr;
lv_obj_t* g_ta = nullptr;
lv_obj_t* g_eye = nullptr;
TextOkFn g_onOk = nullptr;
char g_out[128];

// ---- dikey klavye haritalari ----
// Mod tuslari LVGL'in kendi metinleri ("abc" / "ABC" / "1#"): varsayilan olay isleyici
// modu bunlardan degistirir. Tamam/Iptal klavyenin ustunde ayri butonlar.
#define K(w) static_cast<lv_buttonmatrix_ctrl_t>(LV_BUTTONMATRIX_CTRL_POPOVER | (w))
#define F(w) static_cast<lv_buttonmatrix_ctrl_t>(LV_KEYBOARD_CTRL_BUTTON_FLAGS | (w))
#define DIGITS "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n"
#define DIGITS_CTRL K(2), K(2), K(2), K(2), K(2), K(2), K(2), K(2), K(2), K(2)

const char* const kMapLower[] = {
    DIGITS,
    "q", "w", "e", "r", "t", "y", "u", "i", "o", "p", "\n",
    "a", "s", "d", "f", "g", "h", "j", "k", "l", LV_SYMBOL_BACKSPACE, "\n",
    "ABC", "z", "x", "c", "v", "b", "n", "m", "@", ".", "\n",
    "1#", "_", "-", " ", LV_SYMBOL_LEFT, LV_SYMBOL_RIGHT, ""};
const char* const kMapUpper[] = {
    DIGITS,
    "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "\n",
    "A", "S", "D", "F", "G", "H", "J", "K", "L", LV_SYMBOL_BACKSPACE, "\n",
    "abc", "Z", "X", "C", "V", "B", "N", "M", "@", ".", "\n",
    "1#", "_", "-", " ", LV_SYMBOL_LEFT, LV_SYMBOL_RIGHT, ""};
const char* const kMapSpecial[] = {
    DIGITS,
    "!", "#", "$", "%", "&", "*", "(", ")", "?", "=", "\n",
    "+", "/", "\\", "<", ">", "{", "}", "[", "]", LV_SYMBOL_BACKSPACE, "\n",
    "abc", "~", "^", "|", ";", ":", "'", "\"", ",", "`", "\n",
    "@", "_", "-", " ", LV_SYMBOL_LEFT, LV_SYMBOL_RIGHT, ""};

// harf siralari ayni genislikte; 3. sira sonu silme (genis), 4. sira basi mod tusu (genis)
const lv_buttonmatrix_ctrl_t kCtrlText[] = {
    DIGITS_CTRL,
    K(2), K(2), K(2), K(2), K(2), K(2), K(2), K(2), K(2), K(2),
    K(2), K(2), K(2), K(2), K(2), K(2), K(2), K(2), K(2), F(3),
    F(3), K(2), K(2), K(2), K(2), K(2), K(2), K(2), K(2), K(2),
    F(3), K(2), K(2), static_cast<lv_buttonmatrix_ctrl_t>(7), F(2), F(2)};
const lv_buttonmatrix_ctrl_t kCtrlSpecial[] = {
    DIGITS_CTRL,
    K(2), K(2), K(2), K(2), K(2), K(2), K(2), K(2), K(2), K(2),
    K(2), K(2), K(2), K(2), K(2), K(2), K(2), K(2), K(2), F(3),
    F(3), K(2), K(2), K(2), K(2), K(2), K(2), K(2), K(2), K(2),
    K(3), K(2), K(2), static_cast<lv_buttonmatrix_ctrl_t>(7), F(2), F(2)};
#undef K
#undef F
#undef DIGITS
#undef DIGITS_CTRL

void closeModal() {
    if (g_modal) {
        lv_obj_delete(g_modal);  // LV_EVENT_DELETE isaretcileri sifirlar
    }
}

void accept() {
    if (!g_ta) return;
    strncpy(g_out, lv_textarea_get_text(g_ta), sizeof(g_out) - 1);
    g_out[sizeof(g_out) - 1] = '\0';
    TextOkFn fn = g_onOk;
    closeModal();
    if (fn) fn(g_out);
}

void okCb(lv_event_t*) { accept(); }
void cancelCb(lv_event_t*) { closeModal(); }

void kbCb(lv_event_t* e) {
    const lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_READY) accept();
    else if (code == LV_EVENT_CANCEL) closeModal();
}

void eyeCb(lv_event_t*) {
    if (!g_ta) return;
    const bool hidden = lv_textarea_get_password_mode(g_ta);
    lv_textarea_set_password_mode(g_ta, !hidden);
    lv_label_set_text(lv_obj_get_child(g_eye, 0), hidden ? LV_SYMBOL_EYE_CLOSE : LV_SYMBOL_EYE_OPEN);
}

lv_obj_t* topButton(lv_obj_t* parent, const char* txt, uint32_t bg, lv_event_cb_t cb) {
    lv_obj_t* b = lv_button_create(parent);
    lv_obj_set_height(b, lv_pct(100));
    lv_obj_set_width(b, LV_SIZE_CONTENT);
    styleActionButton(b, bg);
    lv_obj_set_style_pad_hor(b, 12, 0);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, nullptr);
    lv_obj_t* l = lv_label_create(b);
    lv_label_set_text(l, txt);
    lv_obj_center(l);
    return b;
}

}  // namespace

void openTextInput(const char* title, const char* initial, bool password, uint16_t maxLen,
                   TextOkFn onOk) {
    closeModal();
    g_onOk = onOk;
    if (maxLen == 0 || maxLen > sizeof(g_out) - 1) maxLen = sizeof(g_out) - 1;

    g_modal = lv_obj_create(lv_screen_active());
    lv_obj_set_size(g_modal, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(g_modal, lv_color_hex(kColBg), 0);
    lv_obj_set_style_bg_opa(g_modal, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(g_modal, 0, 0);
    lv_obj_set_style_radius(g_modal, 0, 0);
    lv_obj_set_style_pad_hor(g_modal, 4, 0);
    lv_obj_set_style_pad_top(g_modal, 10, 0);
    lv_obj_set_style_pad_bottom(g_modal, 6, 0);
    lv_obj_set_style_pad_row(g_modal, 8, 0);
    lv_obj_remove_flag(g_modal, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(g_modal, LV_FLEX_FLOW_COLUMN);
    lv_obj_move_foreground(g_modal);
    lv_obj_add_event_cb(g_modal, [](lv_event_t*) {
        g_modal = nullptr;
        g_ta = nullptr;
        g_eye = nullptr;
    }, LV_EVENT_DELETE, nullptr);

    // ---- baslik ----
    lv_obj_t* ttl = lv_label_create(g_modal);
    lv_label_set_text(ttl, title);
    lv_label_set_long_mode(ttl, LV_LABEL_LONG_DOT);
    lv_obj_set_width(ttl, lv_pct(100));
    lv_obj_set_style_text_color(ttl, lv_color_hex(kColMuted), 0);
    lv_obj_set_style_pad_hor(ttl, 2, 0);

    // ---- metin kutusu ----
    g_ta = lv_textarea_create(g_modal);
    lv_textarea_set_one_line(g_ta, true);
    lv_textarea_set_max_length(g_ta, maxLen);
    lv_textarea_set_text(g_ta, initial ? initial : "");
    lv_textarea_set_password_mode(g_ta, password);
    lv_textarea_set_password_show_time(g_ta, 1200);
    lv_obj_set_width(g_ta, lv_pct(100));
    lv_obj_set_style_text_font(g_ta, &mixn_font_20, 0);
    lv_obj_set_style_bg_color(g_ta, lv_color_hex(kColSurface), 0);
    lv_obj_set_style_border_color(g_ta, lv_color_hex(kColAccent2), 0);
    lv_obj_set_style_border_width(g_ta, 2, 0);
    lv_obj_set_style_radius(g_ta, kRadius, 0);
    lv_obj_set_style_pad_ver(g_ta, 8, 0);
    lv_obj_add_state(g_ta, LV_STATE_FOCUSED);  // imlec gorunsun

    // ---- [goz][Iptal][Tamam] ----
    lv_obj_t* top = box(g_modal, LV_FLEX_FLOW_ROW, 6);
    lv_obj_set_size(top, lv_pct(100), kRowHSm);
    if (password) {
        g_eye = topButton(top, LV_SYMBOL_EYE_OPEN, kColSurface2, eyeCb);
        lv_obj_set_width(g_eye, 52);
    }
    lv_obj_t* cancel = topButton(top, tr(Str::CANCEL), kColSurface, cancelCb);
    lv_obj_set_width(cancel, 1);
    lv_obj_set_flex_grow(cancel, 2);
    char ok[32];
    lv_snprintf(ok, sizeof(ok), LV_SYMBOL_OK "  %s", tr(Str::OK));
    lv_obj_t* okb = topButton(top, ok, kColAccent2, okCb);
    lv_obj_set_width(okb, 1);
    lv_obj_set_flex_grow(okb, 3);

    // klavye ekranin altina yaslansin
    lv_obj_t* spacer = box(g_modal, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_grow(spacer, 1);

    // ---- klavye ----
    lv_obj_t* kb = lv_keyboard_create(g_modal);
    lv_keyboard_set_map(kb, LV_KEYBOARD_MODE_TEXT_LOWER, kMapLower, kCtrlText);
    lv_keyboard_set_map(kb, LV_KEYBOARD_MODE_TEXT_UPPER, kMapUpper, kCtrlText);
    lv_keyboard_set_map(kb, LV_KEYBOARD_MODE_SPECIAL, kMapSpecial, kCtrlSpecial);
    lv_keyboard_set_mode(kb, LV_KEYBOARD_MODE_TEXT_LOWER);
    lv_obj_set_size(kb, lv_pct(100), 5 * 44 + 4 * 4);
    lv_keyboard_set_textarea(kb, g_ta);
    lv_obj_set_style_bg_opa(kb, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(kb, 0, 0);
    lv_obj_set_style_pad_all(kb, 0, 0);
    lv_obj_set_style_pad_row(kb, 4, 0);
    lv_obj_set_style_pad_column(kb, 3, 0);
    lv_obj_set_style_text_font(kb, fontBody(), LV_PART_ITEMS);
    lv_obj_set_style_radius(kb, 6, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(kb, lv_color_hex(kColSurface2), LV_PART_ITEMS);
    // mod / silme / ok tuslari (CHECKED) koyu yuzey
    lv_obj_set_style_bg_color(kb, lv_color_hex(kColSurface), LV_PART_ITEMS | LV_STATE_CHECKED);
    lv_obj_set_style_text_color(kb, lv_color_hex(kColText), LV_PART_ITEMS | LV_STATE_CHECKED);
    lv_obj_set_style_text_color(kb, lv_color_hex(kColText), LV_PART_ITEMS);
    lv_obj_add_event_cb(kb, kbCb, LV_EVENT_READY, nullptr);
    lv_obj_add_event_cb(kb, kbCb, LV_EVENT_CANCEL, nullptr);
}

}  // namespace ui
