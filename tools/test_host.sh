#!/usr/bin/env sh
set -eu
mkdir -p .pio/host-tests
SANITIZERS=${SANITIZERS--fsanitize=address,undefined}
${CC:-cc} -std=c11 -Wall -Wextra -Werror -pedantic \
    $SANITIZERS -g -I firmware/include \
    -I tests/support tests/unit/test_foundation.c tests/support/mock_hardware.c \
    firmware/src/foundation.c firmware/src/classifier.c firmware/src/features.c \
    firmware/src/inference.c \
    firmware/src/log_buffer.c \
    firmware/src/sensor_validation.c firmware/src/module_diagnostics.c \
    -lm -o .pio/host-tests/test_foundation
BIN=.pio/host-tests/test_foundation
[ -f "$BIN.exe" ] && BIN="$BIN.exe"
ASAN_OPTIONS=detect_leaks=0 "$BIN"
