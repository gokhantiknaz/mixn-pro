#include "keypad.h"

#include <Arduino.h>
#include <lvgl.h>

namespace {

uint32_t g_key = 0;
bool g_pending = false;  // bir sonraki okumada PRESSED bildir

void readCb(lv_indev_t* /*indev*/, lv_indev_data_t* data) {
    while (Serial.available() > 0) {
        int c = Serial.read();
        uint32_t k = 0;
        switch (c) {
            case 'n': case 'j': case '\t': k = LV_KEY_NEXT;  break;
            case 'p': case 'k':            k = LV_KEY_PREV;  break;
            case '\r': case '\n': case ' ': k = LV_KEY_ENTER; break;
            case 27:                       k = LV_KEY_ESC;   break;
            case '+': case '=':            k = LV_KEY_RIGHT; break;
            case '-': case '_':            k = LV_KEY_LEFT;  break;
            default: break;
        }
        if (k) {
            g_key = k;
            g_pending = true;
        }
    }

    data->key = g_key;
    if (g_pending) {
        data->state = LV_INDEV_STATE_PRESSED;
        g_pending = false;  // sonraki cagri RELEASED -> tam bir "click"
    } else {
        data->state = LV_INDEV_STATE_RELEASED;
    }
}

}  // namespace

namespace hal {

void keypadInit() {
    lv_group_t* g = lv_group_create();
    lv_group_set_default(g);  // sonradan olusturulan odaklanabilir widget'lar buraya

    lv_indev_t* kp = lv_indev_create();
    lv_indev_set_type(kp, LV_INDEV_TYPE_KEYPAD);
    lv_indev_set_read_cb(kp, readCb);
    lv_indev_set_group(kp, g);
}

}  // namespace hal
