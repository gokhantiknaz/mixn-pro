#pragma once
#include <stdint.h>

// Bip sesi - karttaki I2S hoparlor amfisi uzerinden (ayri buzzer pini yok).
// Hoparlor karttaki MX1.25-2P soketine takilir; takili degilse sessizce calisir.
namespace hal {

// displayInit()'ten SONRA cagrilmali (PCF8574 + LVGL timer kullanir).
void buzzerInit();

// freqHz Hz'te durationMs boyunca calar; cagri bloklamaz.
void buzzerBeep(uint16_t freqHz, uint16_t durationMs);

}  // namespace hal
