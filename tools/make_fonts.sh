#!/bin/sh
# Regenerate the LVGL bitmap fonts from Barlow Condensed (SIL Open Font License, see fonts/OFL.txt).
# BPP (default 2): glyph alpha depth. 2 bpp = 4 edge levels, half the bitmap size and less blending per glyph.
# Needs: npm i -g lv_font_conv ; TTFs from github.com/google/fonts/tree/main/ofl/barlowcondensed
set -e
TTF=${1:-/opt/fonts}
OUT=$(dirname "$0")/../firmware/components/dashui/fonts
ASCII=0x20-0x7E,0xB0
conv() { # name ttf size range
  lv_font_conv --no-compress --no-prefilter --bpp "${BPP:-2}" --size "$3" --font "$TTF/$2" -r "$4" \
    --format lvgl --lv-include lvgl.h -o "$OUT/$1.c"
}
conv dash_font_label_16 BarlowCondensed-Medium.ttf 16 $ASCII
conv dash_font_label_22 BarlowCondensed-SemiBold.ttf 22 $ASCII
conv dash_font_value_40 BarlowCondensed-SemiBold.ttf 40 $ASCII
conv dash_font_value_60 BarlowCondensed-SemiBold.ttf 60 $ASCII
conv dash_font_big_160 BarlowCondensed-Bold.ttf 160 0x20-0x2E,0x30-0x39,0x44,0x4E,0x50,0x52
