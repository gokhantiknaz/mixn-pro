#include <lvgl.h>
#include <stdint.h>

#include "i18n/i18n.h"
#include "services/settings.h"
#include "ui/theme.h"
#include "ui/ui.h"

// Dil secici. Ilk acilista (dil hic secilmemis) geri butonsuz, secince ana
// ekrana gider; Ayarlar'dan acilinca geri = Ayarlar.
namespace ui {

namespace {

bool g_firstRun = false;

void pickCb(lv_event_t* e) {
    const auto l = static_cast<i18n::Lang>(
        reinterpret_cast<intptr_t>(lv_event_get_user_data(e)));
    applyLanguage(l);
    open(g_firstRun ? ScreenId::Home : ScreenId::Settings);
}

}  // namespace

lv_obj_t* buildLanguage() {
    g_firstRun = !settings().languageChosen();

    // Baslik yok: uc dilli "Dil / Language / Sprache" 320 px'e sigmiyor, kirpilip
    // kayiyordu; butonlardaki dil adlari zaten yeterli (P25).
    lv_obj_t* c = makeScreen("", /*showBack=*/!g_firstRun,
                             ScreenId::Settings);
    lv_obj_set_flex_align(c, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(c, 12, 0);

    const i18n::Lang cur = i18n::lang();
    for (int i = 0; i < static_cast<int>(i18n::Lang::COUNT); ++i) {
        const auto l = static_cast<i18n::Lang>(i);
        const bool active = !g_firstRun && l == cur;

        lv_obj_t* b = lv_button_create(c);
        lv_obj_set_width(b, lv_pct(100));
        lv_obj_set_height(b, 56);
        if (active) {
            stylePrimaryButton(b);
        } else {
            styleActionButton(b, kColSurface);
            lv_obj_set_style_text_font(b, fontH2(), 0);
        }
        lv_obj_add_event_cb(b, pickCb, LV_EVENT_CLICKED,
                            reinterpret_cast<void*>(static_cast<intptr_t>(i)));
        lv_obj_t* lbl = lv_label_create(b);
        if (active) {
            lv_label_set_text_fmt(lbl, LV_SYMBOL_OK "  %s", i18n::langName(l));
        } else {
            lv_label_set_text(lbl, i18n::langName(l));
        }
        lv_obj_center(lbl);
    }

    return lv_obj_get_parent(c);
}

}  // namespace ui
