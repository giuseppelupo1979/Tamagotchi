#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
CLI="${ARDUINO_CLI:-$(command -v arduino-cli || true)}"
if [ -z "$CLI" ]; then CLI='/Applications/Arduino IDE.app/Contents/Resources/app/lib/backend/resources/arduino-cli'; fi
if [ ! -x "$CLI" ]; then echo 'Installa Arduino CLI o imposta ARDUINO_CLI al suo percorso.' >&2; exit 1; fi
FLAGS='-DUSER_SETUP_LOADED -DUSE_HSPI_PORT -DST7789_DRIVER -DTFT_WIDTH=240 -DTFT_HEIGHT=320 -DTFT_RGB_ORDER=TFT_BGR -DTFT_MISO=12 -DTFT_MOSI=13 -DTFT_SCLK=14 -DTFT_CS=15 -DTFT_DC=2 -DTFT_RST=-1 -DTFT_BL=21 -DTFT_BACKLIGHT_ON=HIGH -DLOAD_GLCD -DLOAD_FONT2 -DLOAD_FONT4 -DSPI_FREQUENCY=40000000 -DSPI_TOUCH_FREQUENCY=2500000'
"$CLI" compile --fqbn esp32:esp32:esp32 --board-options PartitionScheme=min_spiffs,UploadSpeed=115200 --build-path /tmp/tamagotchi-build --output-dir "$PWD/build" --build-property "compiler.cpp.extra_flags=$FLAGS" .
