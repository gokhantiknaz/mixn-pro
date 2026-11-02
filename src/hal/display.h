#pragma once
#include <lvgl.h>
#include <stdint.h>

// Ekran + dokunmatik donanim katmani - Open Nextion ONX3248G035 (ESP32-S3, dahili
// 3.5" ST7796 320x480 dikey + CST826 kapasitif). Arayuz v1 (ESP32+ILI9341)
// ile ayni tutuldu; ui/ katmani degismeden calisir.
namespace hal {

void displayInit();

// Arka isik parlakligi (0..100). LEDC PWM, dogrudan GPIO (kart uzerinde harici
// kablolama gerektirmez).
void setBacklight(uint8_t percent);

// CST826 kapasitif dokunmatik icin no-op (kalibrasyon gerekmiyor). Ayarlar
// ekranindaki mevcut cagriyla uyumluluk icin arayuz korunuyor.
void recalibrateTouch();

}  // namespace hal
