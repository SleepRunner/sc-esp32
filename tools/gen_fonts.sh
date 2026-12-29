#!/bin/sh
# Rebuilds firmware/components/ui/fonts from Roboto Condensed. Needs Node.js and tools/.venv.
set -e
cd "$(dirname "$0")/.."
src=${1:?usage: gen_fonts.sh RobotoCondensed-variable.ttf}
out=firmware/components/ui/fonts
tmp=$(mktemp -d)
for w in 500 700; do
    tools/.venv/bin/fonttools varLib.instancer -q "$src" wght=$w -o "$tmp/$w.ttf"
done
conv() {
    npx --yes lv_font_conv@1.5.3 --font "$tmp/$2.ttf" --size "$1" --bpp 4 --format lvgl --no-compress \
        -r 0x20-0x7E,0xA0-0x17F,0x400-0x45F,0x490-0x491,0x2013-0x2014,0x2018-0x201E,0x2022,0x2026,0x203A \
        --lv-include lvgl.h --lv-font-name "sc_font_$1" -o "$out/sc_font_$1.c"
}
conv 11 500; conv 14 700; conv 18 700; conv 24 700
