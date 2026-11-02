#include "motor.h"

#include <Arduino.h>

#include "pwm.h"

namespace {
// IO12: FPC-24P konnektoru + UART1 Grove soketi (RXD). Kamera/mikrofon/
// hoparlor/SD ile cakismaz, strapping pini degil (decisions.md P9).
// Kapi -> ~220 ohm -> MOSFET; motor devresi ../mixn/docs/wiring.html#motor.
constexpr uint8_t kPin = 12;
constexpr uint8_t kChannel = 2;    // LEDC kanal 2/3 -> timer 1 (arka isik: kanal 0)
constexpr uint32_t kFreq = 25000;  // duyulmaz
constexpr uint8_t kResBits = 8;

bool g_ready = false;
}  // namespace

namespace hal {

void motorInit() {
    // PWM baglanana kadar kapi kesin LOW (acilista motor kipirdamasin).
    pinMode(kPin, OUTPUT);
    digitalWrite(kPin, LOW);
    g_ready = pwmAttach(kPin, kChannel, kFreq, kResBits);
    if (g_ready) {
        pwmWrite(kPin, kChannel, 0);
    } else {
        Serial.println("[motor] LEDC baglanamadi - motor devre disi");
    }
}

void motorSetRaw(uint8_t duty) {
    if (g_ready) pwmWrite(kPin, kChannel, duty);
}

}  // namespace hal
