#!/usr/bin/env bash
# Builds and runs the desktop unit tests for the pure logic layer.
# Requires only a host C++ compiler (g++/clang++); no hardware, no network.
#
#   bash test/desktop/run_tests.sh
#
# Run from the project root, or from anywhere: paths resolve from this script.

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(cd "$SCRIPT_DIR/../.." && pwd)"
OUT_DIR="$PROJECT_ROOT/.pio/desktop-tests"

CXX="${CXX:-g++}"
if ! command -v "$CXX" >/dev/null 2>&1; then
    echo "error: no C++ compiler found (tried '$CXX'); set CXX=/path/to/compiler" >&2
    exit 1
fi

mkdir -p "$OUT_DIR"

echo "Compiling logic tests with $CXX ..."
"$CXX" -std=c++11 -Wall -Wextra -Werror -O1 \
    -I "$PROJECT_ROOT/src" \
    "$SCRIPT_DIR/test_logic.cpp" \
    "$PROJECT_ROOT/src/logic/door_lock_state.cpp" \
    "$PROJECT_ROOT/src/logic/access_control.cpp" \
    "$PROJECT_ROOT/src/logic/nfc_poll_logic.cpp" \
    "$PROJECT_ROOT/src/logic/button_press_logic.cpp" \
    "$PROJECT_ROOT/src/config.cpp" \
    -o "$OUT_DIR/test_logic"

echo "Running tests ..."
"$OUT_DIR/test_logic"
