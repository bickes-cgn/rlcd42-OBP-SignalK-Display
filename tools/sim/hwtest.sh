#!/bin/bash
# Compiles main.cpp, the web server, the display driver and the Signal K client
# against PC stand-ins of the ESP32 API and runs the checks in hw_main.cpp.
set -e
cd "$(dirname "$0")"
./build.sh > /dev/null
EXT=${EXT:-$PWD/ext}
OUT=build
INC="-Ihwstubs -Istubs -I$EXT/EpoxyDuino/cores/epoxy -I$EXT/gfx -I$EXT/ArduinoJson/src -I$EXT/SunRise -I../../lib/obp60 -I../../src"
FLAGS="-std=gnu++17 -O1 -w -DBOARD_OBP60S3 -DEPOXY_DUINO -DARDUINO=10819 -DSIMULATOR -include hwstubs/esp32_stub.h $INC"
for s in ../../src/main.cpp ../../src/Audio.cpp ../../src/WebUI.cpp ../../src/RlcdPanel.cpp ../../src/SkClient.cpp ../../src/SkAuth.cpp hw_main.cpp; do
  g++ $FLAGS -c $s -o $OUT/hw_$(basename $s .cpp).o
done
OBJS=$(ls $OUT/*.o | grep -v "sim_main.o\|/hw_")
g++ $OBJS $OUT/hw_*.o -o $OUT/hwtest
mkdir -p hwout
./$OUT/hwtest hwout
