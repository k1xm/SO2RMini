# Native firmware regression tests

Run the full suite from the repository root:

```sh
bash host-tests/run.sh
bash host-tests/run-hardware.sh
```

The first script includes the full protocol, timing, editing and simulated EEPROM cases; the second checks the production hardware GPIO definitions in both hardware builds. The historical individual test commands below are optional. Neither script verifies physical AVR timing or actual radio behavior.

From archive root:

    for t in smoke editing; do
        g++ -std=c++11 -Wall -Wextra -Ihost-tests/stubs -ISO2RMini SO2RMini/{Keyer,KeyerProtocol,Morse,PaddleMemory,ManualKeyer}.cpp host-tests/config_stub.cpp host-tests/$t.cpp -o /tmp/mini-$t && /tmp/mini-$t || exit 1
    done
    g++ -std=c++11 -Wall -Wextra -ISO2RMini SO2RMini/PaddleMemory.cpp host-tests/paddle.cpp -o /tmp/mini-paddle && /tmp/mini-paddle

Host tests do not exercise AVR EEPROM, OTRSP parser or interrupt concurrency. Pot test requires ENABLE_SPEED_POT=1 in BuildConfig.h and same source list.

Manual state-machine tests:

    g++ -std=c++11 -Wall -Wextra -Ihost-tests/stubs -ISO2RMini SO2RMini/{ManualKeyer,PaddleMemory}.cpp host-tests/manual.cpp -o /tmp/mini-manual && /tmp/mini-manual

These tests do not exercise RadioTick or actual GPIO/interrupt timing.

Paddle echo tests:

    g++ -std=c++11 -Wall -Wextra -Ihost-tests/stubs -ISO2RMini SO2RMini/{ManualKeyer,PaddleMemory,Morse}.cpp host-tests/echo.cpp -o /tmp/mini-echo && /tmp/mini-echo
    g++ -std=c++11 -Wall -Wextra -Ihost-tests/stubs -ISO2RMini SO2RMini/{Keyer,KeyerProtocol,Morse,PaddleMemory,ManualKeyer}.cpp host-tests/config_stub.cpp host-tests/echo_protocol.cpp -o /tmp/mini-echo-protocol && /tmp/mini-echo-protocol

## 0.8A complete regression

    bash host-tests/run.sh

Includes actual RadioTick/OTRSP integration with simulated GPIO/serial and RAM configuration, plus pot-enabled variant in temporary copy. No AVR timing or EEPROM hardware verification.

## 0.9-dev7
The full run.sh suite includes tx_handoff.cpp, which exercises the real OTRSP parser and RadioTick with simulated GPIO and command timing: both handoff directions, DXLog clear/status sequence and natural final spacing, active interruption, superseding selection, explicit clear, held paddle, foot interlock and pending host PTT. The pot variant tests six-bit solicited and unsolicited reports, fixed 99 WPM and full standalone range. No AVR timing measurements are implied.

## 0.9-dev8
The complete runner now also tests the default late computer echo at
30 and 99 WPM, including a simulated echo-driven host providing the next
character during letter spacing, and selectable early echo after PTT lead.
Pot testing includes ignored closed-session 07 requests before open and
after close/reset. All four protocol variants check VECHO readback and
closed/open-session pot command handling. Configuration in these tests
is a RAM fixture, not actual AVR EEPROM.

## 0.9-dev9
The runner adds profile_persistence.cpp using the real configuration
record code with simulated EEPROM and includes startup profile protocol
checks in all four pot/debug combinations. Select/edit are RAM-only;
VPSAVE saves the selected startup ID, and VSAVE saves general settings plus
the selected ID. Native results do not verify physical EEPROM write timing.

## 0.9-dev11
The runner tests both pot configurations under both timing policies with
host_range.cpp, measuring simulated CW timing and checking report bytes,
live range, stored settings and host close. Protocol tests include the
same basic KT05 range sequence through the real OTRSP parser.

## Dev15 ordinary manual host break-in

`manual_host_breakin.cpp` uses the real WinKey byte parser, RadioTick and manual engine with simulated AVR GPIO. Run in both potentiometer builds; 48 combinations of auto PTT, hang selection, paddle and clear phase per build, plus held paddle, event gating, takeover clear, host close/open and acceptance after recovery. `debug_protocol.cpp` checks live speed telemetry during C6 and C2 in all four pot/debug combinations. See [qualification summary](../docs/QUALIFICATION_DEV20.md).

## Dev20 logger editing

`logger_editing.cpp` runs in the full suite and checks 27 echo/idle/CW/PTT
replays against the real parser and keyer, including the exact dev19 N1MM
failure, two buffered speed commands, WK3 pointer evidence, safe invalid
positions, wrap, flow control and all five WriteLog baseline cases. Native
clock/packet scheduling is simulated, not a physical AVR or logger test.
