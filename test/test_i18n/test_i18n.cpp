#include <string.h>
#include <unity.h>

#include <string>

#include "i18n/i18n.h"

using i18n::Lang;
using i18n::Str;

void setUp() { i18n::setLang(Lang::TR); }
void tearDown() {}

namespace {

constexpr int kLangs = static_cast<int>(Lang::COUNT);
constexpr int kStrs = static_cast<int>(Str::COUNT);

// printf argumanlarinin sirasi: "%s %u %%" -> "su". "%%" arguman almaz, dile
// gore yeri degisebilir ("%65" / "65%") -> sayilmaz.
std::string specifiers(const char* s) {
    std::string out;
    for (const char* p = s; *p; ++p) {
        if (*p != '%') continue;
        ++p;
        if (*p == '%') continue;
        while (*p && strchr("-+ #0123456789.*l", *p)) ++p;  // bayrak/genislik
        if (!*p) break;
        out += *p;
    }
    return out;
}

// UTF-8 coz; gecersiz dizi -> -1
long nextCodepoint(const unsigned char*& p) {
    unsigned c = *p++;
    if (c < 0x80) return c;
    int extra = (c >> 5) == 0x6 ? 1 : (c >> 4) == 0xE ? 2 : (c >> 3) == 0x1E ? 3 : -1;
    if (extra < 0) return -1;
    long cp = c & (0x3F >> extra);
    for (int i = 0; i < extra; ++i) {
        if ((*p & 0xC0) != 0x80) return -1;
        cp = (cp << 6) | (*p++ & 0x3F);
    }
    return cp;
}

// tools/gen_fonts.sh TEXT_RANGE ile ayni olmali
bool inFont(long cp) {
    return cp == '\n' || (cp >= 0x20 && cp <= 0x7E) || (cp >= 0xA0 && cp <= 0xFF) ||
           cp == 0x11E || cp == 0x11F || cp == 0x130 || cp == 0x131 || cp == 0x15E ||
           cp == 0x15F || cp == 0x2022;
}

}  // namespace

void test_all_strings_present() {
    for (int s = 0; s < kStrs; ++s) {
        for (int l = 0; l < kLangs; ++l) {
            const char* t = i18n::tr(static_cast<Str>(s), static_cast<Lang>(l));
            TEST_ASSERT_NOT_NULL(t);
            char msg[48];
            snprintf(msg, sizeof(msg), "bos metin: str %d lang %d", s, l);
            TEST_ASSERT_TRUE_MESSAGE(t[0] != '\0', msg);
        }
    }
}

void test_placeholders_match() {
    for (int s = 0; s < kStrs; ++s) {
        const std::string ref = specifiers(i18n::tr(static_cast<Str>(s), Lang::TR));
        for (int l = 1; l < kLangs; ++l) {
            const char* t = i18n::tr(static_cast<Str>(s), static_cast<Lang>(l));
            char msg[96];
            snprintf(msg, sizeof(msg), "yer tutucu farkli: str %d lang %d \"%s\"", s, l, t);
            TEST_ASSERT_EQUAL_STRING_MESSAGE(ref.c_str(), specifiers(t).c_str(), msg);
        }
    }
}

void test_glyphs_in_font() {
    for (int s = 0; s < kStrs; ++s) {
        for (int l = 0; l < kLangs; ++l) {
            const char* t = i18n::tr(static_cast<Str>(s), static_cast<Lang>(l));
            const auto* p = reinterpret_cast<const unsigned char*>(t);
            while (*p) {
                const long cp = nextCodepoint(p);
                char msg[96];
                snprintf(msg, sizeof(msg), "fontta yok U+%04lX: str %d lang %d \"%s\"", cp, s,
                         l, t);
                TEST_ASSERT_TRUE_MESSAGE(cp >= 0 && inFont(cp), msg);
            }
        }
    }
    for (int l = 0; l < kLangs; ++l) {
        const auto* p = reinterpret_cast<const unsigned char*>(i18n::langName(static_cast<Lang>(l)));
        while (*p) TEST_ASSERT_TRUE(inFont(nextCodepoint(p)));
    }
}

void test_lang_switch_and_names() {
    TEST_ASSERT_EQUAL_STRING("Kaydet", i18n::tr(Str::SAVE));
    i18n::setLang(Lang::EN);
    TEST_ASSERT_EQUAL_STRING("Save", i18n::tr(Str::SAVE));
    TEST_ASSERT_EQUAL_STRING("Calcium", i18n::paramName(mixn::ParamType::CA));
    TEST_ASSERT_EQUAL_STRING("High", i18n::statusName(mixn::Status::High));
    i18n::setLang(Lang::DE);
    TEST_ASSERT_EQUAL_STRING("Speichern", i18n::tr(Str::SAVE));
    TEST_ASSERT_EQUAL_STRING("Karbonathärte", i18n::paramName(mixn::ParamType::KH));
    TEST_ASSERT_EQUAL_STRING("Deutsch", i18n::langName(Lang::DE));
    // gecersiz indeks -> tr
    TEST_ASSERT_EQUAL(Lang::TR, i18n::langFromIndex(0xFF));
}

void test_number_localization() {
    char b[16];
    strcpy(b, "8.4");
    i18n::localizeNumber(b);
    TEST_ASSERT_EQUAL_STRING("8,4", b);  // tr
    i18n::setLang(Lang::EN);
    strcpy(b, "0.05");
    i18n::localizeNumber(b);
    TEST_ASSERT_EQUAL_STRING("0.05", b);
    TEST_ASSERT_EQUAL_STRING(".", i18n::decimalSep());
    i18n::setLang(Lang::DE);
    TEST_ASSERT_EQUAL_STRING(",", i18n::decimalSep());
}

void test_date_and_percent_formats() {
    TEST_ASSERT_EQUAL_STRING("%d.%m.%Y", i18n::dateFormat(3));
    char b[16];
    snprintf(b, sizeof(b), i18n::tr(Str::PERCENT_FMT), 65);
    TEST_ASSERT_EQUAL_STRING("%65", b);
    i18n::setLang(Lang::EN);
    TEST_ASSERT_EQUAL_STRING("%d/%m/%Y", i18n::dateFormat(3));
    snprintf(b, sizeof(b), i18n::tr(Str::PERCENT_FMT), 65);
    TEST_ASSERT_EQUAL_STRING("65%", b);
    i18n::setLang(Lang::DE);
    snprintf(b, sizeof(b), i18n::tr(Str::PERCENT_FMT), 65);
    TEST_ASSERT_EQUAL_STRING("65 %", b);
}

void test_relative_days() {
    char b[24];
    TEST_ASSERT_TRUE(i18n::relativeDays(0, b, sizeof(b)));
    TEST_ASSERT_EQUAL_STRING("bugün", b);
    TEST_ASSERT_TRUE(i18n::relativeDays(1, b, sizeof(b)));
    TEST_ASSERT_EQUAL_STRING("dün", b);
    TEST_ASSERT_TRUE(i18n::relativeDays(5, b, sizeof(b)));
    TEST_ASSERT_EQUAL_STRING("5 gün", b);
    TEST_ASSERT_TRUE(i18n::relativeDays(15, b, sizeof(b)));
    TEST_ASSERT_EQUAL_STRING("2 hafta", b);
    TEST_ASSERT_FALSE(i18n::relativeDays(60, b, sizeof(b)));
    TEST_ASSERT_FALSE(i18n::relativeDays(-1, b, sizeof(b)));
    i18n::setLang(Lang::DE);
    TEST_ASSERT_TRUE(i18n::relativeDays(13, b, sizeof(b)));
    TEST_ASSERT_EQUAL_STRING("13 Tage", b);
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_all_strings_present);
    RUN_TEST(test_placeholders_match);
    RUN_TEST(test_glyphs_in_font);
    RUN_TEST(test_lang_switch_and_names);
    RUN_TEST(test_number_localization);
    RUN_TEST(test_date_and_percent_formats);
    RUN_TEST(test_relative_days);
    return UNITY_END();
}
