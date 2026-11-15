#pragma once
#include <stdint.h>

namespace mixn {

// Karistirici kontrolu: on/off + hiz, soft-start rampasi, min-duty tabani.
// Ileride kapali cevrim (hall sensor / tach) buraya drop-in eklenebilir.
class StirController {
   public:
    // Slider'da gorunen 0..100 degeri, gercekte bu ust sinira olceklenir -
    // 2S pil (MT3608 yok) ile tam guc balik senkronunu kaybedecek kadar
    // hizli cikiyordu (15.09 tespit). Ekranda hep 0..100 gorunur, olcekleme
    // sadece applyTarget()'ta yapilir.
    static constexpr uint8_t kMaxSpeedPercent = 50;

    // Guvenlik: elle Baslat ile acilirsa en fazla bu kadar surdukten sonra
    // kendiliginden durur (unutulup uzun sure donmesin diye; ../mixn v1 21.09 karar).
    static constexpr uint32_t kAutoOffMs = 3UL * 60000;
    // "2 dk" hizli calistirma butonu suresi - kAutoOffMs'i gecersiz kilar.
    static constexpr uint32_t kQuickRunMs = 2UL * 60000;

    void begin();
    void tick(uint32_t nowMs);  // ana loop'tan her cagrida

    void setOn(bool on);           // manuel - kAutoOffMs sonra kendiliginden durur
    void startTimed(uint32_t ms);  // ms sonra otomatik durur (or. "2 dk" butonu)
    void toggle() { setOn(!on_); }
    bool isOn() const { return on_; }
    bool isSpinning() const { return curDuty_ > 0.5f; }

    // Otomatik durmaya kalan sure (ms); calismiyorken 0.
    uint32_t remainingMs() const { return on_ ? autoOffRemainingMs_ : 0; }

    // Dusuk pil vb. - kilitliyken calistirilamaz, calisiyorsa durur.
    void setLocked(bool locked);
    bool isLocked() const { return locked_; }

    void setSpeed(uint8_t percent);  // kullanici hizi 0..100
    uint8_t speed() const { return speed_; }

   private:
    void applyTarget();

    bool on_ = false;
    bool locked_ = false;
    uint8_t speed_ = 60;
    uint32_t lastMs_ = 0;
    uint32_t autoOffRemainingMs_ = 0;  // calismiyorken 0; calisirken geri sayar
    float curDuty_ = 0.0f;
    float targetDuty_ = 0.0f;

    // Kick-start: motor her acilista kisa sure yuksek guce "tekme" atar,
    // sonra hedef hiza yumusak gecer (statik surtunmeyi kirmak icin).
    bool kickPending_ = false;
    uint32_t kickUntilMs_ = 0;
};

}  // namespace mixn
