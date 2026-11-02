#include "ui/theme.h"

namespace ui {

namespace {
// bir rengi kabaca koyulastir (basili durum icin)
uint32_t darken(uint32_t rgb, uint8_t amt) {
    uint32_t r = (rgb >> 16) & 0xFF, g = (rgb >> 8) & 0xFF, b = rgb & 0xFF;
    r = r > amt ? r - amt : 0;
    g = g > amt ? g - amt : 0;
    b = b > amt ? b - amt : 0;
    return (r << 16) | (g << 8) | b;
}
}  // namespace

void themeInit() {
    lv_display_t* disp = lv_display_get_default();
    lv_theme_t* th = lv_theme_default_init(
        disp, lv_color_hex(kColPrimary), lv_color_hex(kColAccent2),
        /*dark=*/true, fontBody());
    lv_display_set_theme(disp, th);
}

lv_color_t statusColor(mixn::Status s) {
    switch (s) {
        case mixn::Status::Low:   return lv_color_hex(kColLow);
        case mixn::Status::Ideal: return lv_color_hex(kColIdeal);
        case mixn::Status::High:  return lv_color_hex(kColHigh);
    }
    return lv_color_hex(kColMuted);
}

void styleActionButton(lv_obj_t* btn, uint32_t bgColor) {
    lv_obj_set_style_bg_color(btn, lv_color_hex(bgColor), 0);
    lv_obj_set_style_bg_color(btn, lv_color_hex(darken(bgColor, 24)), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(btn, kRadius, 0);
    lv_obj_set_style_border_width(btn, 0, 0);
    lv_obj_set_style_shadow_width(btn, 0, 0);
    lv_obj_set_style_text_color(btn, lv_color_hex(kColText), 0);
    lv_obj_set_style_text_font(btn, fontBody(), 0);
    // basinca hafif kucul - dokunsal geri bildirim
    lv_obj_set_style_transform_width(btn, -2, LV_STATE_PRESSED);
    lv_obj_set_style_transform_height(btn, -2, LV_STATE_PRESSED);
}

void stylePrimaryButton(lv_obj_t* btn) {
    styleActionButton(btn, kColPrimary);
    lv_obj_set_style_bg_color(btn, lv_color_hex(kColPrimaryDim), LV_STATE_PRESSED);
    lv_obj_set_style_text_font(btn, fontH2(), 0);
    lv_obj_set_style_shadow_width(btn, 12, 0);
    lv_obj_set_style_shadow_ofs_y(btn, 3, 0);
    lv_obj_set_style_shadow_opa(btn, LV_OPA_30, 0);
    lv_obj_set_style_shadow_color(btn, lv_color_hex(kColPrimary), 0);
}

void styleCard(lv_obj_t* obj) {
    lv_obj_set_style_bg_color(obj, lv_color_hex(kColSurface), 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(obj, kRadius, 0);
    lv_obj_set_style_border_width(obj, 0, 0);
    lv_obj_set_style_pad_all(obj, kGapTight, 0);
}

}  // namespace ui
