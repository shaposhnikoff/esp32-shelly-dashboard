#!/bin/sh
# Regenerates src/fonts/dash_*.c. Needs npm and Python with fonttools and brotli:
#   uv run --with fonttools --with brotli sh tools/generate_fonts.sh
set -eu
cd "$(dirname "$0")/.."
T=.pio/font-tool
mkdir -p "$T/roboto" "$T/barlow" src/fonts
npm pack @fontsource/roboto-condensed@5.2.5 --pack-destination "$T" --silent
tar -xzf "$T/fontsource-roboto-condensed-5.2.5.tgz" -C "$T/roboto"
npm pack @fontsource/barlow-condensed@5.2.5 --pack-destination "$T" --silent
tar -xzf "$T/fontsource-barlow-condensed-5.2.5.tgz" -C "$T/barlow"
python3 tools/tabular_digits.py \
  "$T/barlow/package/files/barlow-condensed-latin-300-normal.woff" "$T/barlow-tabular.ttf"

R="$T/roboto/package/files/roboto-condensed"
conv() {
  npx --yes lv_font_conv@1.5.3 --bpp 4 --format lvgl --no-compress --no-kerning \
    --lv-include lvgl.h "$@"
}

for font in total_244 phase_128; do
  conv --size "${font#*_}" --font "$T/barlow-tabular.ttf" --symbols '0123456789.-–' \
    --output "src/fonts/dash_$font.c"
done
for size in 64 34; do
  conv --size "$size" --font "$R-cyrillic-300-normal.woff" --symbols 'кВт' \
    --output "src/fonts/dash_unit_$size.c"
done
conv --size 46 --font "$R-cyrillic-300-normal.woff" --symbols 'ВА' --output src/fonts/dash_unit_46.c
conv --size 46 --font "$R-latin-700-normal.woff" --symbols '0123456789.-–' \
  --output src/fonts/dash_value_46.c
conv --size 30 --font "$R-latin-700-normal.woff" --range 0x20-0x5A \
  --font "$R-cyrillic-700-normal.woff" --range 0x410-0x42F --output src/fonts/dash_header_30.c
conv --size 26 --font "$R-latin-700-normal.woff" --symbols 'L123' --output src/fonts/dash_name_26.c
conv --size 22 --font "$R-latin-700-normal.woff" --symbols ' 0123456789' \
  --font "$R-cyrillic-700-normal.woff" --symbols 'кВт' --output src/fonts/dash_scale_22.c
