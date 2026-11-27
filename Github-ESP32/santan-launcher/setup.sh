#!/usr/bin/env bash
# Copies the display layer, LVGL config and local libraries from PULSEON_FIRMWARE
# and creates include/secrets.h for your Wi-Fi details.
# Usage: ./setup.sh [path-to-PULSEON_FIRMWARE]
#        default: ~/my-project/PULSEON/PULSEON_FIRMWARE
set -euo pipefail

FW="${1:-$HOME/my-project/PULSEON/PULSEON_FIRMWARE}"
HERE="$(cd "$(dirname "$0")" && pwd)"

for need in lv_conf.h src/display/DisplayManager.cpp src/display/DisplayManager.h \
            lib/ESP32_Display_Panel lib/ESP32_IO_Expander; do
  if [ ! -e "$FW/$need" ]; then
    echo "Missing $FW/$need. Pass the PULSEON_FIRMWARE path as the first argument." >&2
    exit 1
  fi
done

# 1. LVGL config, with the fonts and widgets the dashboard uses switched on.
cp -v "$FW/lv_conf.h" "$HERE/lv_conf.h"
for opt in LV_FONT_UNSCII_8 LV_FONT_MONTSERRAT_20 LV_USE_TABVIEW LV_USE_BAR \
           LV_USE_BUTTON LV_USE_BUTTONMATRIX LV_USE_LABEL; do
  sed -i -E "s/^(#define ${opt})[[:space:]]+0/\1 1/" "$HERE/lv_conf.h"
done
echo "LVGL options now:"
grep -nE "^#define (LV_FONT_UNSCII_8|LV_FONT_MONTSERRAT_(14|20)|LV_USE_TABVIEW|LV_USE_BAR|LV_USE_BUTTON|LV_USE_BUTTONMATRIX|LV_USE_LABEL)[[:space:]]" "$HERE/lv_conf.h" || true
echo "(an option missing from this list is on by default)"

# 2. Display + touch + backlight layer.
mkdir -p "$HERE/src/display"
cp -v "$FW/src/display/DisplayManager.cpp" "$FW/src/display/DisplayManager.h" "$HERE/src/display/"

# 3. Local libraries (PULSEON carries a customised Viewe 2.8" board header).
mkdir -p "$HERE/lib"
rm -rf "$HERE/lib/ESP32_Display_Panel" "$HERE/lib/ESP32_IO_Expander"
cp -r "$FW/lib/ESP32_Display_Panel" "$FW/lib/ESP32_IO_Expander" "$HERE/lib/"
echo "Copied lib/ESP32_Display_Panel and lib/ESP32_IO_Expander"

# 4. UI size, so touch and display match PULSEON.
if [ -f "$FW/include/app_config.h" ]; then
  W=$(grep -hE '^[[:space:]]*#define[[:space:]]+PULSEON_UI_WIDTH[[:space:]]'  "$FW/include/app_config.h" | awk '{print $3}' | head -1)
  H=$(grep -hE '^[[:space:]]*#define[[:space:]]+PULSEON_UI_HEIGHT[[:space:]]' "$FW/include/app_config.h" | awk '{print $3}' | head -1)
  if [ -n "${W:-}" ] && [ -n "${H:-}" ]; then
    sed -i -E "s/^#define PULSEON_UI_WIDTH .*/#define PULSEON_UI_WIDTH $W/"   "$HERE/include/app_config.h"
    sed -i -E "s/^#define PULSEON_UI_HEIGHT .*/#define PULSEON_UI_HEIGHT $H/" "$HERE/include/app_config.h"
    echo "UI size set to ${W}x${H} (from PULSEON)"
  else
    echo "Could not read PULSEON_UI_WIDTH/HEIGHT; check include/app_config.h by hand."
  fi
fi

# 5. Wi-Fi / GitHub settings (git-ignored).
if [ ! -f "$HERE/include/secrets.h" ]; then
  cp "$HERE/include/secrets.example.h" "$HERE/include/secrets.h"
  echo
  echo ">>> Created include/secrets.h. Edit it now: set WIFI_SSID and WIFI_PASS."
else
  echo "include/secrets.h already exists, left unchanged."
fi

echo
echo "Next: edit include/secrets.h, plug in the board, then: pio run -t upload"
