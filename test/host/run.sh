#!/bin/sh
# Host-side test of the real firmware code (UI, MAVLink/NMEA, settings, alerts,
# LEDs, web page) on a PC, using stubs for the ESP32/Arduino parts.
# Usage: test/host/run.sh [variant ...]     (default: all variants)
# Variants: tdisplay_relay round_relay tdisplay_wifi tdisplay_espnow plain s032_relay s032_wifi
# Needs: g++, gcc, git, make-style shell tools. First run fetches LVGL and MAVLink.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../.." && pwd)
DEPS="$HERE/.deps"; BUILD="$HERE/build"
mkdir -p "$DEPS" "$BUILD"

# --- dependencies (versions match platformio.ini) ---
[ -d "$DEPS/lvgl" ] || git clone -q --depth 1 --branch v8.3.11 https://github.com/lvgl/lvgl.git "$DEPS/lvgl"
[ -d "$DEPS/mavlink" ] || git clone -q --depth 1 https://github.com/mavlink/c_library_v2.git "$DEPS/mavlink"

CFLAGS_LV="-DLV_CONF_INCLUDE_SIMPLE -DLV_LVGL_H_INCLUDE_SIMPLE -I$HERE/stub -I$ROOT/include -I$DEPS/lvgl -w -O1"
if [ ! -f "$BUILD/lvgl.done" ] || [ "$ROOT/include/lv_conf.h" -nt "$BUILD/lvgl.done" ]; then
  echo "Compiling LVGL (once)..."
  mkdir -p "$BUILD/lvobj"
  cd "$DEPS/lvgl"
  xargs -P 8 -I{} sh -c 'o="$2/$(echo "$1" | sed "s#/#_#g").o"; gcc -c $3 "$1" -o "$o"' _ {} "$BUILD/lvobj" "$CFLAGS_LV" < "$HERE/lvfiles.txt"
  touch "$BUILD/lvgl.done"
fi

cxx11_check() { # flags...  the ESP32 core builds with -std=gnu++11
  for f in $(ls "$ROOT"/src/*.cpp | grep -v gateway_main); do
    g++ -std=gnu++11 -fsyntax-only -Wall -Wextra -Wno-unused-parameter -Werror -DLV_CONF_INCLUDE_SIMPLE \
        -I"$HERE/stub" -I"$ROOT/include" -I"$ROOT/src" -isystem "$DEPS/lvgl" -isystem "$DEPS/mavlink" "$@" "$f"
  done
  g++ -std=gnu++11 -fsyntax-only -Wall -Wextra -Wno-unused-parameter -Werror -I"$HERE/stub" -I"$ROOT/include" -I"$ROOT/src" "$ROOT/src/gateway_main.cpp"
}

build_run() { # name, flags...
  name=$1; shift
  out="$BUILD/$name"; mkdir -p "$out"
  echo "== $name"
  cxx11_check "$@"
  g++ -std=gnu++17 -DLV_CONF_INCLUDE_SIMPLE -DLV_LVGL_H_INCLUDE_SIMPLE -I"$HERE/stub" -I"$ROOT/include" -I"$ROOT/src" \
      -I"$DEPS/lvgl" -I"$DEPS/mavlink" -w "$@" "$HERE/test_main.cpp" \
      $(ls "$ROOT"/src/*.cpp | grep -v gateway_main) "$BUILD"/lvobj/*.o -o "$out/test"
  # Not piped straight to tail: that would hide a failing test's exit status.
  status=0
  (cd "$out" && ./test > output.txt 2>&1) || status=$?
  tail -n 40 "$out/output.txt"
  [ $status -eq 0 ] || { grep FAIL "$out/output.txt" || true; echo "$name: tests FAILED ($status)"; exit 1; }
}

ALL="tdisplay_relay round_relay tdisplay_wifi tdisplay_espnow plain s032_relay s032_wifi"
TD="-DLED_PIN=27 -DLED_COUNT=8 -DBUZZER_PIN=32 -DTFT_BL=4"
S032="-DDISPLAY_S032=1 -DBUZZER_PIN=26 -DBUZZER_TONE_HZ=2500 -DTFT_BL=27"
for v in ${@:-$ALL}; do
  case $v in
    tdisplay_relay) build_run $v -DDISPLAY_TDISPLAY=1 -DRELAY_WIFI=1 $TD ;;
    round_relay)    build_run $v -DRELAY_WIFI=1 -DTFT_BL=3 ;;
    tdisplay_wifi)  build_run $v -DDISPLAY_TDISPLAY=1 -DTELEMETRY_VIA_WIFI=1 $TD ;;
    tdisplay_espnow) build_run $v -DDISPLAY_TDISPLAY=1 -DTELEMETRY_VIA_ESPNOW=1 $TD ;;
    plain)          build_run $v -DTFT_BL=3 ;;
    s032_relay)     build_run $v $S032 -DRELAY_WIFI=1 ;;
    s032_wifi)      build_run $v $S032 -DTELEMETRY_VIA_WIFI=1 ;;
    *) echo "unknown variant $v"; exit 2 ;;
  esac
done
