#pragma once
// uisim: Arduino.h yerine gecen en kucuk taklit (sadece ui/ ve services/ icin).
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>

uint32_t millis();
void delay(uint32_t ms);

struct SimSerial {
    template <class... A>
    int printf(const char* fmt, A... a) {
        return ::printf(fmt, a...);
    }
    void println(const char* s = "") { ::puts(s); }
    void print(const char* s) { ::fputs(s, stdout); }
    void begin(unsigned long) {}
};
extern SimSerial Serial;

template <class T, class L, class H>
T constrain(T x, L lo, H hi) {
    return x < lo ? static_cast<T>(lo) : (x > hi ? static_cast<T>(hi) : x);
}
using std::max;
using std::min;
