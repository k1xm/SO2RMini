#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT
for variant in HW_MINI HW_MINIPLUS; do
    cp -r SO2RMini "$build/$variant"
    sed -i "s/^#define HARDWARE_TYPE HW_MINI$/#define HARDWARE_TYPE $variant/" "$build/$variant/BuildConfig.h"
    echo "$variant"
    g++ -std=c++11 -Wall -Wextra -Werror -D__AVR_ATmega328P__ -DF_CPU=16000000UL -Ihost-tests/stubs -I"$build/$variant" host-tests/hardware_production.cpp -o "$build/test"
    "$build/test"
done
