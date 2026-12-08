#!/usr/bin/env bash
# Builds and runs the native googletest suites with g++, without PlatformIO, with address and undefined behavior
# sanitizers. The dependencies (googletest, ArduinoJson) must already be in .pio/libdeps/native.
#
# Usage: ./run-native.sh [suite...]
#   ./run-native.sh                  all suites in test/
#   ./run-native.sh hal audio_standard
set -euo pipefail
cd "$(dirname "$0")"

GTEST=.pio/libdeps/native/googletest
JSON=.pio/libdeps/native/ArduinoJson/src
BUILD=.pio/native-build
JOBS=$(nproc)

if [[ ! -d $GTEST || ! -d $JSON ]]; then
  echo "Missing $GTEST or $JSON: the native dependencies were not downloaded yet." >&2
  exit 1
fi

INCLUDES=(-I "$GTEST/googletest/include" -I "$GTEST/googlemock/include" -I "$JSON")
for lib in lib/*/; do
  INCLUDES+=(-I "${lib%/}")
done
FLAGS=(-std=gnu++17 -DUNIT_TEST -O0 -g -Wall -Wextra -fsanitize=address,undefined)
export FLAGS_STRING="${FLAGS[*]} ${INCLUDES[*]}"

# Compiles $1 into $2 (used by xargs)
compile() {
  mkdir -p "$(dirname "$2")"
  # shellcheck disable=SC2086
  g++ $FLAGS_STRING -c "$1" -o "$2"
}
export -f compile

# googletest does not change: built once
mkdir -p "$BUILD"
for part in googletest/src/gtest-all.cc googlemock/src/gmock-all.cc; do
  object="$BUILD/$(basename "$part" .cc).o"
  if [[ ! -f $object ]]; then
    echo "Building $part"
    g++ "${FLAGS[@]}" "${INCLUDES[@]}" -I "$GTEST/googletest" -I "$GTEST/googlemock" -c "$GTEST/$part" -o "$object"
  fi
done

# Module sources go into a static library: every suite links only the objects it uses
rm -rf "$BUILD/modules" "$BUILD/suites"
find -L lib -name "*.cpp" -not -path "*/test/*" -print0 |
  xargs -0 -P "$JOBS" -I {} bash -c 'compile "$1" "'"$BUILD"'/modules/${1%.cpp}.o"' _ {}
find "$BUILD/modules" -name "*.o" -print0 | xargs -0 ar rcs "$BUILD/libmodules.a"

if [[ $# -gt 0 ]]; then
  suites=("$@")
else
  suites=()
  for dir in test/test_*/; do
    dir=${dir%/}
    suites+=("${dir#test/test_}")
  done
fi

failed=()
for suite in "${suites[@]}"; do
  dir="test/test_$suite"
  if [[ ! -d $dir ]]; then
    echo "Unknown suite: $suite" >&2
    failed+=("$suite")
    continue
  fi
  echo "=== $suite"
  find "$dir" -name "*.cpp" -print0 |
    xargs -0 -P "$JOBS" -I {} bash -c 'compile "$1" "'"$BUILD"'/suites/${1%.cpp}.o"' _ {}
  mapfile -d '' objects < <(find "$BUILD/suites/$dir" -name "*.o" -print0)
  g++ "${FLAGS[@]}" "${objects[@]}" "$BUILD/libmodules.a" "$BUILD/gtest-all.o" "$BUILD/gmock-all.o" -lpthread \
    -o "$BUILD/test_$suite"
  if ! "$BUILD/test_$suite" --gtest_brief=1; then
    failed+=("$suite")
  fi
done

if [[ ${#failed[@]} -gt 0 ]]; then
  echo "FAILED: ${failed[*]}" >&2
  exit 1
fi
echo "All suites passed: ${suites[*]}"
