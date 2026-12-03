#pragma once
// uisim --live: Windows penceresi (live_win.cpp).
#include <stdint.h>

struct LiveInput {
    int x = 0, y = 0;
    bool pressed = false;
    bool screenshot = false;
};

bool liveOpen(int w, int h, const uint16_t* fb);
bool livePump(LiveInput& in);  // false = pencere kapandi
void livePresent();
uint32_t liveNowMs();
void liveSleep(uint32_t ms);
