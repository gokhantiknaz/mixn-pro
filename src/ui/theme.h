#pragma once
#include <lvgl.h>

#include "model/parameter.h"

// MixN gorsel kimlik - renkler, olcek, ortak stiller.
namespace ui {

// ---- Renk paleti (lv_color_hex ile) ----
constexpr uint32_t kColBg      = 0x0B132B;  // koyu lacivert zemin
constexpr uint32_t kColHeader  = 0x18213D;  // ust bar
constexpr uint32_t kColSurface = 0x1E2A47;  // kart
constexpr uint32_t kColSurface2= 0x2A3A5E;  // acik yuzey / basili durum
constexpr uint32_t kColLine    = 0x34456B;  // ince ayirici / kenarlik

constexpr uint32_t kColPrimary = 0x179CE6;  // birincil eylem (Kaydet, Hizli Baslangic)
constexpr uint32_t kColPrimaryDim = 0x0F7CB8;  // birincil - basili
constexpr uint32_t kColAccent  = 0x2E86AB;  // ikincil mavi
constexpr uint32_t kColAccent2 = 0x3CC7C0;  // teal vurgu (sekme cizgisi vb.)
constexpr uint32_t kColHistory = 0x2FA36A;  // Gecmis
constexpr uint32_t kColGraph   = 0x4C6A99;  // Grafik

constexpr uint32_t kColText    = 0xF3F6F9;  // birincil metin
constexpr uint32_t kColMuted   = 0x93A0B7;  // ikincil metin (birim, tarih)
constexpr uint32_t kColFaint   = 0x63708C;  // ucuncul (ipucu)

constexpr uint32_t kColLow     = 0xF2A73E;  // dusuk  - doygun amber
constexpr uint32_t kColIdeal   = 0x37D183;  // ideal  - canli yesil
constexpr uint32_t kColHigh    = 0xEF5350;  // yuksek - net kirmizi

// ---- Olcek (320x480 dikey) ----
constexpr int kScreenW   = 320;
constexpr int kScreenH   = 480;
constexpr int kHeaderH   = 48;   // ust bar (baslik + geri + saat/pil)
constexpr int kPadScreen = 12;   // ekran ic bosluk
constexpr int kGap       = 10;   // bloklar arasi
constexpr int kGapTight  = 6;    // blok ici
constexpr int kRadius    = 10;   // buton / kart kose
constexpr int kRowH      = 46;   // standart buton yuksekligi
constexpr int kRowHSm    = 40;   // kompakt buton

// ---- Tipografi rolleri (boyut + renk ile hiyerarsi; tek agirlik) ----
// 14-20 px: mixn_font_* (tools/gen_fonts.sh, tr/de harfli) - cevrilen metin bunlarla.
// 28/42 px: LVGL'in hazir ASCII fontu - SADECE rakam, birim, "MixN", ikon.
inline const lv_font_t* fontDisplay() { return &lv_font_montserrat_42; }  // buyuk deger
inline const lv_font_t* fontH1()      { return &lv_font_montserrat_28; }
inline const lv_font_t* fontH2()      { return &mixn_font_20; }  // ekran/bolum basligi
inline const lv_font_t* fontBody()    { return &mixn_font_16; }  // buton, satir
inline const lv_font_t* fontLabel()   { return &mixn_font_14; }  // birim, tarih, ipucu

void themeInit();

lv_color_t statusColor(mixn::Status s);

// Standart eylem butonu: kose, golgesiz, basinca koyulasan zemin.
void styleActionButton(lv_obj_t* btn, uint32_t bgColor);

// Birincil eylem butonu (Kaydet / Hizli Baslangic) - parlak, basili geri bildirimli.
void stylePrimaryButton(lv_obj_t* btn);

// Kart kabu (yuvarlak kose, koyu yuzey).
void styleCard(lv_obj_t* obj);

}  // namespace ui
