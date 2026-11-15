#include "services/stir.h"

#include "hal/buzzer.h"
#include "hal/motor.h"

namespace mixn {

namespace {
constexpr float kMinRaw = 60.0f;                    // ~%24 - stir bar takilmasin
constexpr float kMaxRaw = 255.0f;
constexpr float kRampPerMs = kMaxRaw / 1400.0f;     // ~1.4 sn tam rampa

// Kick-start: acilista kisa sure bu guce sicrar (statik surtunmeyi kirar),
// sonra normal rampa ile gercek hedefe gecer (yukari ya da asagi olabilir).
constexpr float kKickRaw = 0.80f * kMaxRaw;         // ~204/255
constexpr uint32_t kKickDurationMs = 300;
constexpr float kKickRampPerMs = kMaxRaw / 200.0f;  // kicke ~200ms'de ulas
}  // namespace

void StirController::begin() {
    hal::motorInit();
    lastMs_ = 0;
    curDuty_ = 0.0f;
}

void StirController::applyTarget() {
    if (speed_ == 0) {
        targetDuty_ = 0.0f;
        return;
    }
    // Ekranda gorunen 0..100 degeri, gercek uygulanan gucu 0..kMaxSpeedPercent
    // araligina olcekler (ekranda hep 0..100 gosterilir, kullaniciya bu
    // olcekleme hic gosterilmez).
    const float effective = kMaxSpeedPercent * (speed_ / 100.0f);
    targetDuty_ = kMinRaw + (kMaxRaw - kMinRaw) * (effective / 100.0f);
}

void StirController::setSpeed(uint8_t percent) {
    if (percent > 100) percent = 100;
    speed_ = percent;
    applyTarget();
}

void StirController::setOn(bool on) {
    if (on && locked_) return;  // dusuk pil vb.
    if (on_ == on) return;
    on_ = on;
    applyTarget();
    if (on_) {
        kickPending_ = true;
        autoOffRemainingMs_ = kAutoOffMs;
    } else {
        autoOffRemainingMs_ = 0;
    }
    hal::buzzerBeep(on ? 1300 : 750, 60);
}

void StirController::startTimed(uint32_t ms) {
    setOn(true);
    if (on_) autoOffRemainingMs_ = ms;  // suresini kAutoOffMs yerine ms'e gecersiz kil
}

void StirController::setLocked(bool locked) {
    locked_ = locked;
    if (locked_ && on_) setOn(false);
}

void StirController::tick(uint32_t nowMs) {
    const uint32_t dt = (lastMs_ == 0) ? 0 : (nowMs - lastMs_);
    lastMs_ = nowMs;

    if (on_ && autoOffRemainingMs_ > 0) {
        if (dt >= autoOffRemainingMs_) {
            autoOffRemainingMs_ = 0;
            setOn(false);
        } else {
            autoOffRemainingMs_ -= dt;
        }
    }

    if (kickPending_) {
        kickUntilMs_ = nowMs + kKickDurationMs;
        kickPending_ = false;
    }

    const float target = on_ ? targetDuty_ : 0.0f;

    if (on_ && nowMs < kickUntilMs_) {
        // Kick fazi: hedeften bagimsiz, once yuksek guce sicra.
        const float step = kKickRampPerMs * static_cast<float>(dt);
        if (curDuty_ < kKickRaw) {
            curDuty_ += step;
            if (curDuty_ > kKickRaw) curDuty_ = kKickRaw;
        }
    } else {
        const float step = kRampPerMs * static_cast<float>(dt);
        if (curDuty_ < target) {
            curDuty_ += step;
            if (curDuty_ > target) curDuty_ = target;
        } else if (curDuty_ > target) {
            curDuty_ -= step;
            if (curDuty_ < target) curDuty_ = target;
        }
    }

    hal::motorSetRaw(static_cast<uint8_t>(curDuty_ + 0.5f));
}

}  // namespace mixn
