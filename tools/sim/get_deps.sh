#!/bin/bash
# Fetches the libraries the desktop simulator is built with.
set -e
cd "$(dirname "$0")"
mkdir -p ext && cd ext
[ -d EpoxyDuino ] || git clone --depth 1 https://github.com/bxparks/EpoxyDuino.git
[ -d gfx ] || git clone --depth 1 --branch 1.11.9 https://github.com/adafruit/Adafruit-GFX-Library.git gfx
[ -d ArduinoJson ] || git clone --depth 1 --branch v7.2.1 https://github.com/bblanchon/ArduinoJson.git
[ -d SunRise ] || git clone --depth 1 https://github.com/signetica/SunRise.git
