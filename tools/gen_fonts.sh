#!/usr/bin/env sh
# MixN Pro arayuz fontlari: Montserrat Medium + LVGL ikonlari (FontAwesome 5),
# ASCII + Latin-1 (de: a o u ss, tr: c o u) + Latin Extended-A'dan tr harfleri
# (G/g breve, I nokta/i noktasiz, S/s cedilla).
#
# Kaynak fontlar tools/fonts/ (LVGL v9.2.2 scripts/built_in_font'tan, OFL lisansli).
# Calistirma (Node 18+ gerekir, lv_font_conv npx ile iner):
#   sh tools/gen_fonts.sh
# Cikti: src/ui/fonts/mixn_font_<boyut>.c  (uretilmis dosya - elle duzenleme)
#
# 28 ve 42 px LVGL'in hazir ASCII fontu olarak kaliyor: sadece rakam/birim/ikon
# gosteriyorlar, cevrilen metin bu boyutlarda kullanilmamali (theme.h).
set -e
cd "$(dirname "$0")/.."

TEXT_FONT=tools/fonts/Montserrat-Medium.ttf
ICON_FONT="tools/fonts/FontAwesome5-Solid+Brands+Regular.woff"
OUT=src/ui/fonts

# ASCII, Latin-1 (derece, nokta, a-o-u umlaut, ss, c cedilla...), tr ozel harfler, bullet
TEXT_RANGE="0x20-0x7E,0xA0-0xFF,0x11E-0x11F,0x130-0x131,0x15E-0x15F,0x2022"
# LVGL'in hazir fontlariyla ayni LV_SYMBOL_* listesi (lv_symbol_def.h)
ICON_RANGE="61441,61448,61451,61452,61453,61457,61459,61461,61465,61468,61473,61478,61479,61480,61502,61507,61512,61515,61516,61517,61521,61522,61523,61524,61543,61544,61550,61552,61553,61556,61559,61560,61561,61563,61587,61589,61636,61637,61639,61641,61664,61671,61674,61683,61724,61732,61787,61931,62016,62017,62018,62019,62020,62087,62099,62189,62212,62810,63426,63650"

mkdir -p "$OUT"
for SIZE in 14 16 18 20; do
    echo "mixn_font_$SIZE"
    npx -y lv_font_conv@1.5.3 \
        --no-compress --no-prefilter --bpp 4 --size "$SIZE" \
        --font "$TEXT_FONT" -r "$TEXT_RANGE" \
        --font "$ICON_FONT" -r "$ICON_RANGE" \
        --format lvgl --force-fast-kern-format \
        --lv-include lvgl.h --lv-font-name "mixn_font_$SIZE" \
        -o "$OUT/mixn_font_$SIZE.c"
done
