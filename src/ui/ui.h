#pragma once
#include <lvgl.h>

#include "i18n/i18n.h"
#include "model/parameter.h"
#include "net/net.h"

#include <time.h>

namespace mixn {
class TestStore;
class Settings;
class StirController;
class TimeService;
}  // namespace mixn

namespace ui {

enum class ScreenId {
    Home, NewTest, History, Graph, Settings, Stir, Language, Dose, DoseParam,
    Wifi, AquaWiz, AwSetup, AwDose,
};

// LVGL temasi + ilk ekran. Isaretcilerin hepsi yasam boyu gecerli olmali.
void init(mixn::TestStore* store, mixn::Settings* settings,
          mixn::StirController* stir, mixn::TimeService* time);

// Acilis animasyonu (screen_splash.cpp). init() cagirir; kSplashMs sonunda -
// ya da ekrana dokunulursa hemen - `next` ekranina gecer.
constexpr uint32_t kSplashMs = 2500;
void splashShow(ScreenId next);

// main loop'tan periyodik cagrilir (header saat/pil tazeleme vb.).
void tick();

void open(ScreenId id);
// Aktif ekrani animasyonsuz yeniden kurar (veri degisti).
void refreshCurrent();
void back();  // ana ekrana doner
void openGraphFor(mixn::ParamType t);  // Grafik, bu parametre secili

mixn::TestStore& store();
mixn::Settings& settings();
mixn::StirController& stir();
mixn::TimeService& timeService();

// Kayit icin zaman damgasi: saat ayarliysa now(), degilse 0.
time_t nowTs();

// Deger / birim gosterimi. Deger aktif dilin ondalik ayiricisiyla (8,4 / 8.4).
int displayValue(mixn::ParamType t, float value, char* out, int cap);
const char* displayUnit(mixn::ParamType t);

// Zaman damgasi -> aktif dilin tarih bicimi (kind: i18n::dateFormat). ts<=0 -> false.
bool formatTs(time_t ts, char* out, int cap, int kind);

// Yuzde metni, dile gore: "%65" (tr), "65%" (en), "65 %" (de).
void formatPercent(int v, char* out, int cap);

// Dili degistirir, kaydeder, arayuzu yeniden kurar.
void applyLanguage(i18n::Lang l);

using i18n::Str;
using i18n::tr;

// Sadece -D MIXN_TOUR ile taniml (tour.cpp). Headless Wokwi gorsel QA.
void startTour();

// Ortak iskelet: ust bar (baslik + geri + saat) olusturur,
// icerik icin doldurulabilir bir konteyner dondurur.
// Konteyner flex-column, 12px pad, kaydirilabilir.
// showBack true ise geri butonu backTo ekranini acar.
lv_obj_t* makeScreen(const char* title, bool showBack,
                     ScreenId backTo = ScreenId::Home);

// Son makeScreen'in baslik etiketi (ornegin Ana ekranda "MixN" daha buyuk).
lv_obj_t* headerTitle();

// Son makeScreen'in ust barina, saatin sagina ikon buton ekler (ornegin Ana ekranda
// Ayarlar disli ikonu).
lv_obj_t* headerAddButton(const char* symbol, ScreenId target);
// Ayni, ama ekran acmak yerine cb cagirir.
lv_obj_t* headerAddAction(const char* symbol, lv_event_cb_t cb);

// Saydam, kenarliksiz, kaydirilmayan flex kutu. Boyut cagirana kalir
// (varsayilan LV_SIZE_CONTENT).
lv_obj_t* box(lv_obj_t* parent, lv_flex_flow_t flow, int32_t gap = 0);

// Mevcut ekranin uzerinde sayisal tus takimi (numpad.cpp). Tamam'a basilinca
// ve giris bos degilse onOk(deger) cagrilir; katman once kapanir, onOk ekrani
// yeniden kurabilir. Ondalik tusu dile gore "," ya da "."; deger hep '.' ile cozulur.
using NumpadOkFn = void (*)(float value);
void openNumpad(const char* title, bool allowDecimal, NumpadOkFn onOk);

// Mevcut ekranin uzerinde metin girisi + klavye (textinput.cpp). Tamam'da onOk(metin)
// (katman once kapanir; metin gecici tampondan, kopyalanmali). password: gizli + goz.
using TextOkFn = void (*)(const char* text);
void openTextInput(const char* title, const char* initial, bool password, uint16_t maxLen,
                   TextOkFn onOk);

// ---- AquaWiz (screen_aquawiz.cpp) ----
// Durum metni + renk (lv_color_hex icin).
uint32_t awStatusText(const net::AwSnapshot& s, char* out, int cap);
// Olcum zamani metni. full: "Son olcum 14:34  (35 dk once)", degilse "35 dk".
// ts<=0 -> "".
void awAgeText(time_t ts, bool full, char* out, int cap);
// Bu etiket her 30 s'de awAgeText ile tazelenir (ekran degisince unutulur; en fazla 2).
void awTrackAgeLabel(lv_obj_t* label, time_t ts, bool full);
// Ana ekran seridi: KH / pH / zaman; dokununca AquaWiz ekrani.
void awHomeStrip(lv_obj_t* parent);

}  // namespace ui
