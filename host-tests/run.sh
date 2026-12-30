#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
# Legacy GPIO integration fixtures model the private prototype.
# Run in a temporary source tree, never change the release default.
root=$(mktemp -d)
trap 'rm -rf "$root"' EXIT
cp -r SO2RMini host-tests "$root/"
cd "$root"
sed -i 's/^#define HARDWARE_TYPE HW_MINI$/#define HARDWARE_TYPE HW_PROTOTYPE/' SO2RMini/BuildConfig.h
build=$(mktemp -d)
trap 'rm -rf "$build" "$root"' EXIT
flags=(-std=c++11 -Wall -Wextra -Ihost-tests/stubs -ISO2RMini)
core=(SO2RMini/{Keyer,KeyerProtocol,Morse,PaddleMemory,PaddleProfile,ManualKeyer}.cpp host-tests/config_stub.cpp)
for t in smoke editing logger_editing echo_protocol computer_echo_timing; do
    g++ "${flags[@]}" "${core[@]}" host-tests/$t.cpp -o "$build/$t"
    "$build/$t"
done
for t in manual echo; do
    g++ "${flags[@]}" SO2RMini/{ManualKeyer,PaddleMemory,Morse}.cpp host-tests/$t.cpp -o "$build/$t"
    "$build/$t"
done
g++ "${flags[@]}" SO2RMini/PaddleMemory.cpp host-tests/paddle.cpp -o "$build/paddle"
"$build/paddle"
g++ "${flags[@]}" -D__AVR_ATmega328P__ -DF_CPU=16000000UL "${core[@]}" SO2RMini/{RadioControl,OTRSP}.cpp host-tests/breakin.cpp -o "$build/breakin"
g++ "${flags[@]}" -Werror -D__AVR_ATmega328P__ -DF_CPU=16000000UL "${core[@]}" SO2RMini/RadioControl.cpp host-tests/manual_host_breakin.cpp -o "$build/manual_host_breakin"
"$build/manual_host_breakin"
"$build/breakin"
g++ "${flags[@]}" -D__AVR_ATmega328P__ -DF_CPU=16000000UL "${core[@]}" SO2RMini/{RadioControl,OTRSP}.cpp host-tests/tx_sequence.cpp -o "$build/tx_sequence"
"$build/tx_sequence"
g++ "${flags[@]}" -Werror -D__AVR_ATmega328P__ -DF_CPU=16000000UL "${core[@]}" SO2RMini/{RadioControl,OTRSP}.cpp host-tests/tx_handoff.cpp -o "$build/tx_handoff"
"$build/tx_handoff"
# Build the pot variant in a temporary copy; leave the production defaults unchanged.
cp -r SO2RMini "$build/pot-src"
sed -i 's/#define ENABLE_SPEED_POT 0/#define ENABLE_SPEED_POT 1/' "$build/pot-src/BuildConfig.h"
g++ -std=c++11 -Wall -Wextra -Ihost-tests/stubs -I"$build/pot-src" "$build/pot-src"/{Keyer,KeyerProtocol,Morse,PaddleMemory,PaddleProfile,ManualKeyer}.cpp host-tests/config_stub.cpp host-tests/pot.cpp -o "$build/pot"
g++ -std=c++11 -Wall -Wextra -Werror -Ihost-tests/stubs -I"$build/pot-src" -D__AVR_ATmega328P__ -DF_CPU=16000000UL "$build/pot-src"/{Keyer,KeyerProtocol,Morse,PaddleMemory,PaddleProfile,ManualKeyer,RadioControl}.cpp host-tests/config_stub.cpp host-tests/manual_host_breakin.cpp -o "$build/manual_host_breakin_pot"
"$build/manual_host_breakin_pot"
"$build/pot"
g++ "${flags[@]}" -Werror "${core[@]}" host-tests/host_range.cpp -o "$build/host_range"
"$build/host_range"
g++ -std=c++11 -Wall -Wextra -Werror -Ihost-tests/stubs -I"$build/pot-src" "$build/pot-src"/{Keyer,KeyerProtocol,Morse,PaddleMemory,PaddleProfile,ManualKeyer}.cpp host-tests/config_stub.cpp host-tests/host_range.cpp -o "$build/host_range_pot"
"$build/host_range_pot"
# Exercise all combinations of optional protocol capabilities.
for pot in 0 1; do
    for debug in 0 1; do
        src="$build/protocol-$pot-$debug"
        cp -r SO2RMini "$src"
        sed -i "s/#define ENABLE_SPEED_POT 0/#define ENABLE_SPEED_POT $pot/;s/#define ENABLE_DEBUG 0/#define ENABLE_DEBUG $debug/" "$src/BuildConfig.h"
        g++ -std=c++11 -Wall -Wextra -Ihost-tests/stubs -I"$src" -D__AVR_ATmega328P__ -DF_CPU=16000000UL "$src"/{Keyer,KeyerProtocol,Morse,PaddleMemory,PaddleProfile,ManualKeyer,RadioControl,OTRSP}.cpp host-tests/config_stub.cpp host-tests/debug_protocol.cpp -o "$build/protocol"
        "$build/protocol"
    done
done
g++ "${flags[@]}" -Werror SO2RMini/{ManualKeyer,PaddleProfile}.cpp host-tests/profile_stage2.cpp -o "$build/profile_stage2"
"$build/profile_stage2"
g++ "${flags[@]}" -Werror "${core[@]}" host-tests/profile_stage3.cpp -o "$build/profile_stage3"
"$build/profile_stage3"
g++ "${flags[@]}" -Werror SO2RMini/ManualKeyer.cpp host-tests/lead.cpp -o "$build/lead"
"$build/lead"
g++ "${flags[@]}" -Werror "${core[@]}" host-tests/operator_edit.cpp -o "$build/operator_edit"
"$build/operator_edit"
g++ "${flags[@]}" -DSO2R_HOST_EEPROM_TEST -Wno-int-to-pointer-cast SO2RMini/{Configuration,PaddleProfile}.cpp host-tests/profile_persistence.cpp -o "$build/profile_persistence"
"$build/profile_persistence"
