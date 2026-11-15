#include <lvgl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ui/theme.h"
#include "ui/ui.h"

namespace ui {

namespace {

// Mevcut ekranin uzerine tam ekran katman (screen_new_test numpad'iyle ayni desen).
// Kaynak: ../mixn v1 numpad.cpp, dil destegi eklendi.
char g_buf[12];
lv_obj_t* g_modal = nullptr;
lv_obj_t* g_label = nullptr;
NumpadOkFn g_onOk = nullptr;

void closeModal() {
    if (g_modal) {
        lv_obj_delete(g_modal);
        g_modal = nullptr;
        g_label = nullptr;
    }
}

void refresh() {
    if (!g_label) return;
    char shown[sizeof(g_buf)];
    snprintf(shown, sizeof(shown), "%s", g_buf[0] ? g_buf : "0");
    i18n::localizeNumber(shown);
    lv_label_set_text(g_label, shown);
}

void keyCb(lv_event_t* e) {
    auto* bm = static_cast<lv_obj_t*>(lv_event_get_target(e));
    uint32_t id = lv_buttonmatrix_get_selected_button(bm);
    const char* txt = lv_buttonmatrix_get_button_text(bm, id);
    if (!txt) return;

    size_t len = strlen(g_buf);
    if (strcmp(txt, LV_SYMBOL_BACKSPACE) == 0) {
        if (len > 0) g_buf[len - 1] = '\0';
    } else if (strcmp(txt, i18n::decimalSep()) == 0) {  // tampon hep '.'
        if (!strchr(g_buf, '.') && len > 0 && len < sizeof(g_buf) - 1) {
            g_buf[len] = '.';
            g_buf[len + 1] = '\0';
        }
    } else if (len < sizeof(g_buf) - 1) {  // rakam
        g_buf[len] = txt[0];
        g_buf[len + 1] = '\0';
    }
    refresh();
}

void okCb(lv_event_t*) {
    // Bos giris = iptal. Geri cagri ekrani yeniden kurabilir, once katmani kapat.
    const bool has = g_buf[0] != '\0';
    const float v = has ? static_cast<float>(atof(g_buf)) : 0.0f;
    NumpadOkFn fn = g_onOk;
    closeModal();
    if (has && fn) fn(v);
}

void cancelCb(lv_event_t*) { closeModal(); }

}  // namespace

void openNumpad(const char* title, bool allowDecimal, NumpadOkFn onOk) {
    closeModal();
    g_onOk = onOk;
    g_buf[0] = '\0';

    g_modal = lv_obj_create(lv_screen_active());
    lv_obj_set_size(g_modal, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(g_modal, lv_color_hex(kColBg), 0);
    lv_obj_set_style_bg_opa(g_modal, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(g_modal, 0, 0);
    lv_obj_set_style_radius(g_modal, 0, 0);
    lv_obj_set_style_pad_all(g_modal, 10, 0);
    lv_obj_remove_flag(g_modal, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(g_modal, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(g_modal, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(g_modal, 8, 0);
    lv_obj_move_foreground(g_modal);
    // Ekran degisince katman da silinir; asili isaretci kalmasin.
    lv_obj_add_event_cb(g_modal, [](lv_event_t*) {
        g_modal = nullptr;
        g_label = nullptr;
    }, LV_EVENT_DELETE, nullptr);

    lv_obj_t* ttl = lv_label_create(g_modal);
    lv_label_set_text(ttl, title);
    lv_obj_set_style_text_color(ttl, lv_color_hex(kColMuted), 0);

    g_label = lv_label_create(g_modal);
    lv_label_set_text(g_label, "0");
    lv_obj_set_style_text_font(g_label, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(g_label, lv_color_hex(kColText), 0);

    static const char* kMap[] = {"7", "8", "9", "\n",
                                 "4", "5", "6", "\n",
                                 "1", "2", "3", "\n",
                                 ".", "0", LV_SYMBOL_BACKSPACE, ""};
    kMap[12] = i18n::decimalSep();  // "," (tr/de) ya da "."
    lv_obj_t* bm = lv_buttonmatrix_create(g_modal);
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
    if (!allowDecimal) {
        lv_buttonmatrix_set_button_ctrl(bm, 9, LV_BUTTONMATRIX_CTRL_DISABLED);  // "."
    }
    lv_obj_add_event_cb(bm, keyCb, LV_EVENT_VALUE_CHANGED, nullptr);

    lv_obj_t* actions = lv_obj_create(g_modal);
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
    lv_obj_add_event_cb(cancel, cancelCb, LV_EVENT_CLICKED, nullptr);
    lv_obj_t* cl = lv_label_create(cancel);
    lv_label_set_text(cl, tr(Str::CANCEL));
    lv_obj_center(cl);

    lv_obj_t* ok = lv_button_create(actions);
    lv_obj_set_height(ok, 44);
    lv_obj_set_flex_grow(ok, 1);
    styleActionButton(ok, kColAccent2);
    lv_obj_add_event_cb(ok, okCb, LV_EVENT_CLICKED, nullptr);
    lv_obj_t* ol = lv_label_create(ok);
    lv_label_set_text(ol, tr(Str::OK));
    lv_obj_center(ol);
}

}  // namespace ui
