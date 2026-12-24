#!/bin/bash
# Desktop simulator: compiles the page code for Linux and renders every page to a PNM image.
# Needs g++ and the libraries fetched by ./get_deps.sh (into ./ext, or set EXT=<dir>)
set -e
cd "$(dirname "$0")"
EXT=${EXT:-$PWD/ext}
OUT=build
# EpoxyDuino has no String::isEmpty() (the ESP32 core has)
grep -q isEmpty $EXT/EpoxyDuino/cores/epoxy/WString.h || sed -i "s|\\(.*unsigned int length(void) const.*\\)|\\1\\n    bool isEmpty(void) const { return length() == 0; }|" $EXT/EpoxyDuino/cores/epoxy/WString.h
mkdir -p $OUT
INC="-Istubs -I$EXT/EpoxyDuino/cores/epoxy -I$EXT/gfx -I$EXT/ArduinoJson/src -I$EXT/SunRise -I../../lib/obp60 -I../../src"
FLAGS="-std=gnu++17 -O1 -w -DBOARD_OBP60S3 -DEPOXY_DUINO -DARDUINO=10819 -DSIMULATOR $INC"
SRCS="$(ls ../../lib/obp60/*.cpp) $EXT/gfx/Adafruit_GFX.cpp $EXT/SunRise/SunRise.cpp \
 $EXT/EpoxyDuino/cores/epoxy/Print.cpp $EXT/EpoxyDuino/cores/epoxy/WString.cpp \
 $EXT/EpoxyDuino/cores/epoxy/Stream.cpp $EXT/EpoxyDuino/cores/epoxy/StdioSerial.cpp $EXT/EpoxyDuino/cores/epoxy/WMath.cpp \
 $EXT/EpoxyDuino/cores/epoxy/avr_stdlib.cpp $EXT/EpoxyDuino/cores/epoxy/IPAddress.cpp \
 ../../src/AppConfig.cpp ../../src/SkValues.cpp ../../src/PageManager.cpp ../../src/PageSystemSK.cpp ../../src/ValueHistory.cpp ../../src/PagePowerHistory.cpp ../../src/Light.cpp ../../src/PageLight.cpp ../../src/Anchor.cpp ../../src/AnchorDraw.cpp ../../src/PageAnchorWatch.cpp ../../src/PageAnchorSignalK.cpp ../../src/Tides.cpp ../../src/PageTides.cpp ../../src/Weather.cpp ../../src/PageForecast.cpp ../../src/MapView.cpp ../../src/PageMap.cpp ../../src/PageAnchorMap.cpp ../../src/NoGoZone.cpp ../../src/SkBrowser.cpp ../../src/RiseSet.cpp ../../src/PageSelectValue.cpp sim_main.cpp"
OBJS=""
# newest header: a changed header rebuilds everything
HDR=$(ls -t ../../lib/obp60/*.h ../../lib/obp60/*.tpp ../../src/*.h | head -1)
fail=0
for s in $SRCS; do
  [ -f "$s" ] || continue
  o=$OUT/$(basename $s .cpp).o
  OBJS="$OBJS $o"
  if [ ! -f $o ] || [ $s -nt $o ] || [ $HDR -nt $o ] || [ -n "$FORCE" ]; then
    g++ $FLAGS -c $s -o $o 2> $OUT/err.txt || { echo "== $s"; grep -m${NERR:-12} "error" $OUT/err.txt; fail=1; rm -f $o; }
  fi
done
[ $fail = 0 ] || exit 1
g++ $OBJS -o $OUT/sim
echo "built $OUT/sim"
