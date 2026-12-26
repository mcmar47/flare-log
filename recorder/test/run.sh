#!/bin/bash
# Tests on a computer, no board needed. "run.sh screens" also draws the screens (after one idf.py build, which fetches LVGL).
set -e; cd "$(dirname "$0")"; mkdir -p out
cc -g -Wall -Wextra -Wno-unused-parameter -Wno-sign-compare -Wno-deprecated-declarations -fsanitize=address,undefined -Istub -o out/test test.c ../main/core.c ../main/store.c && out/test
if [ "$1" = screens ]; then
  L=../managed_components/lvgl__lvgl
  cc -O1 -w -DLV_CONF_SKIP -DLV_COLOR_DEPTH=16 -DLV_FONT_MONTSERRAT_12=1 -DLV_FONT_MONTSERRAT_14=1 -DLV_FONT_MONTSERRAT_20=1 -DLV_FONT_MONTSERRAT_28=1 \
    -I$L -I$L/src -o out/screens screens.c ../main/ui.c $(find $L/src -name '*.c' -not -path '*/drivers/*' -not -path '*/libs/*') $L/src/libs/bin_decoder/*.c && out/screens out/screens.ppm && echo "drew out/screens.ppm"
fi
