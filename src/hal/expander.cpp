#include "expander.h"

#include <Adafruit_PCF8574.h>
#include <Arduino.h>
#include <Wire.h>

namespace {
constexpr uint8_t kAddr = 0x38;

Adafruit_PCF8574 g_pcf;
bool g_ready = false;
uint8_t g_state = 0xFF & ~(1 << hal::exio::kI2sCtrl);
}  // namespace

namespace hal {

bool expanderInit() {
    if (g_ready) return true;
    g_ready = g_pcf.begin(kAddr, &Wire);
    if (g_ready) {
        g_pcf.digitalWriteByte(g_state);
    } else {
        Serial.println("[exio] PCF8574 bulunamadi");
    }
    return g_ready;
}

bool expanderReady() { return g_ready; }

void expanderWrite(uint8_t bit, bool level) {
    if (level) {
        g_state |= (1 << bit);
    } else {
        g_state &= ~(1 << bit);
    }
    if (g_ready) g_pcf.digitalWriteByte(g_state);
}

bool expanderRead(uint8_t bit) { return g_ready && g_pcf.digitalRead(bit); }

}  // namespace hal
