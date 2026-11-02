#pragma once
#include <stdint.h>

// Karistirici DC motoru - LEDC PWM ile MOSFET kapisi, GPIO12 (motor.cpp).
namespace hal {

void motorInit();

// Ham PWM duty 0..255. Hiz/rampa mantigi StirController'da.
void motorSetRaw(uint8_t duty);

}  // namespace hal
