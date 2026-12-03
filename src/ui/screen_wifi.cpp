// Ayarlar -> WiFi (Ultra U12, Pro P27). Ustte baglanti durumu (+ Unut), altinda ag listesi
// (acilista taranir, kayar).
// Aga dokun -> sifre (klavye) -> kaydet + baglan.
#include <lvgl.h>
#include <stdio.h>
#include <string.h>

#include "net/net.h"
#include "ui/theme.h"
#include "ui/ui.h"

namespace ui {

namespace {

constexpr int kMaxAps = 16;
net::WifiAp g_aps[kMaxAps];
int g_apCount = -1;  // -1 taraniyor
char g_selSsid[33];

lv_obj_t* g_card = nullptr;
lv_obj_t* g_stateLbl = nullptr;
lv_obj_t* g_detailLbl = nullptr;
lv_obj_t* g_list = nullptr;
lv_timer_t* g_timer = nullptr;

const char* stateText(net::WifiState s, uint32_t& col) {
    switch (s) {
        case net::WifiState::Connected:     col = kColIdeal; return tr(Str::WIFI_CONNECTED);
        case net::WifiState::Connecting:    col = kColAccent2; return tr(Str::WIFI_CONNECTING);
        case net::WifiState::WrongPassword: col = kColHigh; return tr(Str::WRONG_PASSWORD);
        case net::WifiState::NotFound:      col = kColLow; return tr(Str::WIFI_NOT_FOUND);
        case net::WifiState::Failed:        col = kColLow; return tr(Str::WIFI_FAILED);
        case net::WifiState::NotConfigured:
        default:                            col = kColFaint; return tr(Str::WIFI_OFF);
    }
}

void updateStatus() {
    if (!g_stateLbl) return;
    uint32_t col;
    lv_label_set_text(g_stateLbl, stateText(net::wifiState(), col));
    lv_obj_set_style_text_color(g_stateLbl, lv_color_hex(col), 0);
    if (net::wifiState() == net::WifiState::Connected) {
        char sig[32];
        lv_snprintf(sig, sizeof(sig), tr(Str::WIFI_SIGNAL_FMT), net::wifiRssi());
        lv_label_set_text_fmt(g_detailLbl, "%s  %s", net::wifiIp(), sig);
    } else {
        lv_label_set_text(g_detailLbl, "");
    }
}

void connectTo(const char* pass) {
    net::wifiConnect(g_selSsid, pass);
    open(ScreenId::Wifi);
}

void apCb(lv_event_t* e) {
    const int i = static_cast<int>(reinterpret_cast<intptr_t>(lv_event_get_user_data(e)));
    if (i < 0 || i >= g_apCount) return;
    strncpy(g_selSsid, g_aps[i].ssid, sizeof(g_selSsid) - 1);
    g_selSsid[sizeof(g_selSsid) - 1] = '\0';
    if (!g_aps[i].secure) {
        connectTo("");
        return;
    }
    char title[64];
    lv_snprintf(title, sizeof(title), tr(Str::WIFI_PASS_FMT), g_selSsid);
    openTextInput(title, "", /*password=*/true, 64, [](const char* t) { connectTo(t); });
}

void fillList() {
    if (!g_list) return;
    lv_obj_clean(g_list);
    if (g_apCount <= 0) {
        lv_obj_t* l = lv_label_create(g_list);
        lv_label_set_text(l, tr(g_apCount < 0 ? Str::WIFI_SCANNING : Str::WIFI_NO_NETWORKS));
        lv_obj_set_style_text_color(l, lv_color_hex(kColMuted), 0);
        lv_obj_set_style_pad_all(l, 8, 0);
        return;
    }
    for (int i = 0; i < g_apCount; ++i) {
        const net::WifiAp& ap = g_aps[i];
        lv_obj_t* row = lv_button_create(g_list);
        lv_obj_set_size(row, lv_pct(100), 40);
        styleActionButton(row, kColSurface);
        lv_obj_set_style_radius(row, 6, 0);
        lv_obj_set_style_pad_hor(row, 10, 0);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                              LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(row, 8, 0);
        lv_obj_add_event_cb(row, apCb, LV_EVENT_CLICKED,
                            reinterpret_cast<void*>(static_cast<intptr_t>(i)));
        const bool current = strcmp(ap.ssid, net::wifiSsid()) == 0;

        lv_obj_t* name = lv_label_create(row);
        lv_label_set_text(name, ap.ssid);
        lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
        lv_obj_set_width(name, 1);
        lv_obj_set_flex_grow(name, 1);
        lv_obj_set_style_text_color(name, lv_color_hex(current ? kColAccent2 : kColText), 0);

        lv_obj_t* info = lv_label_create(row);
        lv_label_set_text_fmt(info, "%s%d", ap.secure ? "" : LV_SYMBOL_WARNING " ", ap.rssi);
        lv_obj_set_style_text_font(info, fontLabel(), 0);
        lv_obj_set_style_text_color(info, lv_color_hex(ap.rssi > -67 ? kColMuted : kColFaint), 0);
    }
}

void timerCb(lv_timer_t*) {
    updateStatus();
    if (g_apCount < 0) {
        const int n = net::wifiScanResults(g_aps, kMaxAps);
        if (n >= 0) {
            g_apCount = n;
            fillList();
        }
    }
}

void scanCb(lv_event_t*) {
    g_apCount = -1;
    net::wifiScanStart();
    fillList();
}

void forgetCb(lv_event_t*) {
    net::wifiForget();
    open(ScreenId::Wifi);
}

}  // namespace

lv_obj_t* buildWifi() {
    lv_obj_t* c = makeScreen(tr(Str::WIFI), /*showBack=*/true, ScreenId::Settings);
    lv_obj_set_style_pad_all(c, 8, 0);
    lv_obj_set_style_pad_row(c, 6, 0);
    lv_obj_set_flex_align(c, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    // ---- ust: durum [ikon][ag / durum / ip + sinyal][Unut] ----
    lv_obj_t* card = lv_obj_create(c);
    lv_obj_set_size(card, lv_pct(100), LV_SIZE_CONTENT);
    styleCard(card);
    lv_obj_set_style_pad_all(card, 10, 0);
    lv_obj_remove_flag(card, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(card, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(card, 10, 0);

    lv_obj_t* icon = lv_label_create(card);
    lv_label_set_text(icon, LV_SYMBOL_WIFI);
    lv_obj_set_style_text_font(icon, fontH2(), 0);
    lv_obj_set_style_text_color(
        icon, lv_color_hex(net::wifiState() == net::WifiState::Connected ? kColIdeal : kColMuted), 0);

    lv_obj_t* col = box(card, LV_FLEX_FLOW_COLUMN, 2);
    lv_obj_set_width(col, 1);
    lv_obj_set_flex_grow(col, 1);
    lv_obj_t* ssid = lv_label_create(col);
    lv_label_set_text(ssid, net::wifiConfigured() ? net::wifiSsid() : "-");
    lv_label_set_long_mode(ssid, LV_LABEL_LONG_DOT);
    lv_obj_set_width(ssid, lv_pct(100));
    lv_obj_set_style_text_font(ssid, fontH2(), 0);
    lv_obj_set_style_text_color(ssid, lv_color_hex(kColText), 0);

    g_stateLbl = lv_label_create(col);
    lv_obj_set_style_text_font(g_stateLbl, fontLabel(), 0);
    g_detailLbl = lv_label_create(col);
    lv_label_set_long_mode(g_detailLbl, LV_LABEL_LONG_DOT);
    lv_obj_set_width(g_detailLbl, lv_pct(100));
    lv_obj_set_style_text_font(g_detailLbl, fontLabel(), 0);
    lv_obj_set_style_text_color(g_detailLbl, lv_color_hex(kColMuted), 0);
    g_card = card;
    // Yeniden kurulumda eski ekran YENISI kurulduktan sonra silinir: sadece kendi
    // isaretcilerini sifirla.
    lv_obj_add_event_cb(card, [](lv_event_t* e) {
        if (lv_event_get_target(e) != g_card) return;
        g_card = g_stateLbl = g_detailLbl = nullptr;
    }, LV_EVENT_DELETE, nullptr);

    if (net::wifiConfigured()) {
        lv_obj_t* f = lv_button_create(card);
        lv_obj_set_size(f, LV_SIZE_CONTENT, 36);
        styleActionButton(f, kColSurface2);
        lv_obj_set_style_pad_hor(f, 14, 0);
        lv_obj_set_style_text_color(f, lv_color_hex(kColHigh), 0);
        lv_obj_add_event_cb(f, forgetCb, LV_EVENT_CLICKED, nullptr);
        lv_obj_t* fl = lv_label_create(f);
        lv_label_set_text(fl, tr(Str::FORGET));
        lv_obj_center(fl);
    }

    // ---- aglar ----
    lv_obj_t* head = box(c, LV_FLEX_FLOW_ROW, 6);
    lv_obj_set_width(head, lv_pct(100));
    lv_obj_set_style_pad_left(head, 4, 0);
    lv_obj_set_flex_align(head, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_t* ht = lv_label_create(head);
    lv_label_set_text(ht, tr(Str::WIFI_NETWORKS));
    lv_obj_set_style_text_color(ht, lv_color_hex(kColMuted), 0);
    lv_obj_t* sb = lv_button_create(head);
    lv_obj_set_size(sb, LV_SIZE_CONTENT, 34);
    styleActionButton(sb, kColSurface2);
    lv_obj_set_style_pad_hor(sb, 14, 0);
    lv_obj_add_event_cb(sb, scanCb, LV_EVENT_CLICKED, nullptr);
    lv_obj_t* sl = lv_label_create(sb);
    lv_label_set_text_fmt(sl, LV_SYMBOL_REFRESH "  %s", tr(Str::SCAN));
    lv_obj_center(sl);

    g_list = box(c, LV_FLEX_FLOW_COLUMN, 4);
    lv_obj_set_width(g_list, lv_pct(100));
    lv_obj_set_flex_grow(g_list, 1);
    lv_obj_add_flag(g_list, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(g_list, LV_DIR_VER);
    lv_obj_add_event_cb(g_list, [](lv_event_t* e) {
        if (lv_event_get_target(e) != g_list) return;
        g_list = nullptr;
        if (g_timer) {
            lv_timer_delete(g_timer);
            g_timer = nullptr;
        }
    }, LV_EVENT_DELETE, nullptr);

    lv_obj_t* hint = lv_label_create(c);
    lv_label_set_text(hint, tr(Str::WIFI_ONLY_24));
    lv_obj_set_style_text_font(hint, fontLabel(), 0);
    lv_obj_set_style_text_color(hint, lv_color_hex(kColFaint), 0);
    lv_obj_set_style_pad_left(hint, 4, 0);

    // Liste: onceki tarama varsa hemen goster, yoksa tara.
    if (g_apCount <= 0) {
        g_apCount = -1;
        net::wifiScanStart();
    }
    fillList();
    updateStatus();
    if (g_timer) lv_timer_delete(g_timer);
    g_timer = lv_timer_create(timerCb, 500, nullptr);

    return lv_obj_get_parent(c);
}

}  // namespace ui
