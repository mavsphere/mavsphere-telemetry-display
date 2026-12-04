#!/bin/sh
# Fuzzes the parsers under AddressSanitizer and UndefinedBehaviorSanitizer.
# Usage: test/host/fuzz.sh [rounds] [seed ...]     (default: 100000, seeds 1 2 3)
# Needs the dependencies run.sh fetches (this fetches MAVLink if missing).
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../.." && pwd)
DEPS="$HERE/.deps"; BUILD="$HERE/build/fuzz"
mkdir -p "$DEPS" "$BUILD"
[ -d "$DEPS/mavlink" ] || git clone -q --depth 1 https://github.com/mavlink/c_library_v2.git "$DEPS/mavlink"

SRC="telemetry_link telemetry_store parser_mavlink parser_nmea parser_crsf parser_ltm parser_sport nmea modes
     stream_request settings alerts lost state_json ota_image ranges"
FILES=""
for f in $SRC; do FILES="$FILES $ROOT/src/$f.cpp"; done
[ -f "$ROOT/src/flight_log.cpp" ] && FILES="$FILES $ROOT/src/flight_log.cpp"

g++ -std=gnu++17 -g -O1 -w -fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all \
    -I"$HERE/stub" -I"$ROOT/include" -I"$ROOT/src" -isystem "$DEPS/mavlink" \
    "$HERE/fuzz_main.cpp" $FILES -o "$BUILD/fuzz"

ROUNDS=${1:-100000}
[ $# -gt 0 ] && shift
for seed in ${@:-1 2 3}; do
  UBSAN_OPTIONS=print_stacktrace=1 "$BUILD/fuzz" "$ROUNDS" "$seed"
done
