// Otomatik ekran turu - sadece headless Wokwi ile gorsel QA icin.
// -D MIXN_TOUR ile derlenir ([env:wokwi]). Uretim firmware'inde yer almaz.
#ifdef MIXN_TOUR

#include <lvgl.h>

#include "model/parameter.h"
#include "services/stir.h"
#include "services/test_store.h"
#include "services/time_service.h"
#include "ui/ui.h"

namespace ui {

void debugOpenEntry(int paramIndex);        // screen_new_test.cpp
void debugOpenNumpad();                     // screen_new_test.cpp
void debugOpenHistoryDetail(uint32_t id);   // screen_history.cpp
void debugOpenTimeSet();                    // screen_settings.cpp

namespace {

int g_step = 0;

void seedRecords() {
    mixn::TestStore& s = store();
    if (s.count() > 0) return;
    timeService().setDateTime(2026, 8, 24, 9, 15);
    using P = mixn::ParamType;
    time_t base = timeService().now();
    const int day = 86400;
    s.add(P::KH, 7.6f, "", base - 4 * day);
    s.add(P::KH, 8.1f, "", base - 3 * day);
    s.add(P::CA, 400.0f, "", base - 3 * day);
    s.add(P::KH, 8.9f, "", base - 2 * day);
    s.add(P::PO4, 0.14f, "", base - 2 * day);
    s.add(P::KH, 8.5f, "", base - day);
    s.add(P::CA, 412.0f, "", base - day);
    s.add(P::NO3, 6.5f, "", base - day);
    s.add(P::PO4, 0.09f, "", base - day);
    s.add(P::KH, 8.4f, "aksam olcumu", base);
    s.add(P::PO4, 0.05f, "", base);
}

void tourCb(lv_timer_t*) {
    switch (g_step++) {
        case 0: open(ScreenId::NewTest); break;      // test listesi
        case 1: debugOpenEntry(1); break;            // Ca deger girisi
        case 2: debugOpenNumpad(); break;            // Ca numpad
        case 3: debugOpenEntry(0); break;            // KH (-/+ stepper)
        case 4: seedRecords(); open(ScreenId::History); break;
        case 5: debugOpenHistoryDetail(5); break;    // PO4 0.14 (Yuksek)
        case 6: open(ScreenId::Graph); break;
        case 7: open(ScreenId::Settings); break;
        case 8: debugOpenTimeSet(); break;
        case 9:
            stir().setSpeed(65);
            stir().setOn(true);
            open(ScreenId::Stir);
            break;
        case 10:
        case 11:
        case 12:
            open(ScreenId::Stir);  // ekran goruntusu icin dwell
            break;
        default: open(ScreenId::Home); g_step = 0; break;
    }
}

}  // namespace

void startTour() { lv_timer_create(tourCb, 2200, nullptr); }

}  // namespace ui

#endif  // MIXN_TOUR
