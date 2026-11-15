#pragma once
#include <stdint.h>

#include "model/parameter.h"

// Arayuz dil destegi (tr/en/de). Arduino'dan bagimsiz - native testte calisir.
// Metinler: src/i18n/strings.def. Model katmani dil bilmez; parametre/durum
// adlari burada cevrilir.
namespace i18n {

enum class Lang : uint8_t { TR = 0, EN, DE, COUNT };

enum class Str : uint16_t {
#define MIXN_STR(id, tr, en, de) id,
#include "i18n/strings.def"
#undef MIXN_STR
    COUNT
};

void setLang(Lang l);
Lang lang();
// Dil hic secilmemisse kullanilan: -D MIXN_DEFAULT_LANG=<0 tr|1 en|2 de>, yoksa tr.
Lang defaultLang();
// Gecersiz deger -> TR.
Lang langFromIndex(uint8_t i);

const char* tr(Str s);
const char* tr(Str s, Lang l);

// Dilin kendi adi ("Türkçe", "English", "Deutsch") - dil secicide.
const char* langName(Lang l);

const char* paramName(mixn::ParamType t);
const char* statusName(mixn::Status s);

// Ondalik ayirici: tr/de ",", en "." (numpad tusu icin metin olarak).
const char* decimalSep();
// Sayi metnindeki '.' karakterlerini aktif dilin ayiricisina cevirir (yerinde).
void localizeNumber(char* s);

// strftime bicimi. kind: 0="HH:MM" 1=kisa gun.ay 2=tarih+saat 3=tarih
// tr/de: 24.08 / 24.08.2026, en: 24/08 / 24/08/2026.
const char* dateFormat(int kind);

// Gecen sure, kisa: 0 -> "bugun", 1 -> "dun", 2..13 -> "5 gun", 14..59 -> "3 hafta".
// 60+ gun ya da days < 0 icin false (cagiran tarih yazar).
bool relativeDays(int days, char* out, int cap);

}  // namespace i18n
