#pragma once
#include <lvgl.h>

#include "model/parameter.h"

#include <time.h>

namespace mixn {
class TestStore;
class Settings;
class StirController;
class TimeService;
}  // namespace mixn

namespace ui {

enum class ScreenId { Home, NewTest, History, Graph, Settings, Stir };

// LVGL temasi + ilk ekran. Isaretcilerin hepsi yasam boyu gecerli olmali.
void init(mixn::TestStore* store, mixn::Settings* settings,
          mixn::StirController* stir, mixn::TimeService* time);

// main loop'tan periyodik cagrilir (header saat/pil tazeleme vb.).
void tick();

void open(ScreenId id);
void back();  // ana ekrana doner

mixn::TestStore& store();
mixn::Settings& settings();
mixn::StirController& stir();
mixn::TimeService& timeService();

// Kayit icin zaman damgasi: saat ayarliysa now(), degilse 0.
time_t nowTs();

// Deger / birim gosterimi. Tum parametreler ppm.
int displayValue(mixn::ParamType t, float value, char* out, int cap);
const char* displayUnit(mixn::ParamType t);

// Sadece -D MIXN_TOUR ile taniml (tour.cpp). Headless Wokwi gorsel QA.
void startTour();

// Ortak iskelet: ust bar (baslik + geri + saat) olusturur,
// icerik icin doldurulabilir bir konteyner dondurur.
// Konteyner flex-column, 12px pad, kaydirilabilir.
// showBack true ise geri butonu backTo ekranini acar.
lv_obj_t* makeScreen(const char* title, bool showBack,
                     ScreenId backTo = ScreenId::Home);

}  // namespace ui
