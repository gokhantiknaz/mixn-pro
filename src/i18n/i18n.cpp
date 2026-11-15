#include "i18n/i18n.h"

#include <stdio.h>

namespace i18n {

namespace {

constexpr int kLangCount = static_cast<int>(Lang::COUNT);

const char* const kTable[][kLangCount] = {
#define MIXN_STR(id, tr, en, de) {tr, en, de},
#include "i18n/strings.def"
#undef MIXN_STR
};

static_assert(sizeof(kTable) / sizeof(kTable[0]) == static_cast<int>(Str::COUNT),
              "strings.def tablosu Str ile eslesmiyor");

const char* const kLangNames[kLangCount] = {"Türkçe", "English", "Deutsch"};

#ifndef MIXN_DEFAULT_LANG
#define MIXN_DEFAULT_LANG 0
#endif
Lang g_lang = Lang::TR;

}  // namespace

Lang langFromIndex(uint8_t i) {
    return (i < kLangCount) ? static_cast<Lang>(i) : Lang::TR;
}

void setLang(Lang l) { g_lang = langFromIndex(static_cast<uint8_t>(l)); }
Lang lang() { return g_lang; }
Lang defaultLang() { return langFromIndex(MIXN_DEFAULT_LANG); }

const char* tr(Str s, Lang l) {
    const int i = static_cast<int>(s);
    if (i < 0 || i >= static_cast<int>(Str::COUNT)) return "?";
    return kTable[i][static_cast<int>(langFromIndex(static_cast<uint8_t>(l)))];
}

const char* tr(Str s) { return tr(s, g_lang); }

const char* langName(Lang l) {
    return kLangNames[static_cast<int>(langFromIndex(static_cast<uint8_t>(l)))];
}

const char* paramName(mixn::ParamType t) {
    switch (t) {
        case mixn::ParamType::KH:  return tr(Str::PARAM_KH);
        case mixn::ParamType::CA:  return tr(Str::PARAM_CA);
        case mixn::ParamType::MG:  return tr(Str::PARAM_MG);
        case mixn::ParamType::NO3: return tr(Str::PARAM_NO3);
        case mixn::ParamType::PO4: return tr(Str::PARAM_PO4);
        default:                   return "?";
    }
}

const char* statusName(mixn::Status s) {
    switch (s) {
        case mixn::Status::Low:   return tr(Str::STATUS_LOW);
        case mixn::Status::Ideal: return tr(Str::STATUS_IDEAL);
        case mixn::Status::High:  return tr(Str::STATUS_HIGH);
    }
    return "-";
}

const char* decimalSep() { return (g_lang == Lang::EN) ? "." : ","; }

void localizeNumber(char* s) {
    if (!s) return;
    const char sep = decimalSep()[0];
    for (; *s; ++s) {
        if (*s == '.') *s = sep;
    }
}

const char* dateFormat(int kind) {
    const bool en = (g_lang == Lang::EN);
    switch (kind) {
        case 0:  return "%H:%M";
        case 1:  return en ? "%d/%m" : "%d.%m";
        case 3:  return en ? "%d/%m/%Y" : "%d.%m.%Y";
        default: return en ? "%d/%m/%Y %H:%M" : "%d.%m.%Y %H:%M";
    }
}

bool relativeDays(int days, char* out, int cap) {
    if (!out || cap <= 0 || days < 0 || days >= 60) return false;
    if (days == 0) {
        snprintf(out, cap, "%s", tr(Str::REL_TODAY));
    } else if (days == 1) {
        snprintf(out, cap, "%s", tr(Str::REL_YESTERDAY));
    } else if (days < 14) {
        snprintf(out, cap, tr(Str::REL_DAYS_FMT), static_cast<unsigned>(days));
    } else {
        snprintf(out, cap, tr(Str::REL_WEEKS_FMT), static_cast<unsigned>(days / 7));
    }
    return true;
}

}  // namespace i18n
