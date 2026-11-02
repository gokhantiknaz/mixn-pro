#pragma once
#include <Arduino.h>

// LEDC PWM - arduino-esp32 2.x (kanal tabanli) ve 3.x (pin tabanli) API'leri
// icin ortak sarmalayici. Su an resmi PlatformIO espressif32 platformu core
// 2.0.17 getiriyor; ileride 3.x'e gecilirse cagri yerleri degismez.
// Kanal: 2.x'te ardisik cift kanallar (0/1, 2/3, ...) ayni timer'i paylasir ->
// farkli frekanslar icin farkli cift kullan.
namespace hal {

inline bool pwmAttach(uint8_t pin, uint8_t channel, uint32_t freq, uint8_t resBits) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
    (void)channel;
    return ledcAttach(pin, freq, resBits);
#else
    if (ledcSetup(channel, freq, resBits) == 0) return false;
    ledcAttachPin(pin, channel);
    return true;
#endif
}

inline void pwmWrite(uint8_t pin, uint8_t channel, uint32_t duty) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
    (void)channel;
    ledcWrite(pin, duty);
#else
    (void)pin;
    ledcWrite(channel, duty);
#endif
}

}  // namespace hal
