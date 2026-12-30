# Firmware qualification — accepted 0.9-dev20

Scope: original production Mini, functional freeze. Mini Plus physical beta pending. Radio tests in TEST mode, no RF transmission or RF immunity qualification required (existing hardware). The two native host regression runners were repeated successfully during this documentation checkpoint. Physical results are from the existing qualification sessions, not newly performed.

| Test | Evidence | Result |
|---|---|---|
| D19A–D | operator upgrade/default/save/restart tests; temporary settings discarded, VSAVE persists | pass |
| D19E–L | physical CW/PTT timing, table below | pass |
| OP1–9 | actual radio sidetone/audio, TX/RX combinations, latch, paddle takeover, footswitch handoff, manual modes, mic continuity | operator pass |
| D20A | Mini compile, FW/API/capability and saved lead | pass |
| D20B/C | live N1MM normal and corrected edit | pass |
| Additional N1MM | multiple deletion/insertion, audible | operator pass |
| D20D–H | WriteLog WK1, 15 WPM, five regressions | log and audible pass |
| NULL-01–03 | physical MORTTY capture | pass |
| WT-01–04 | Win-Test character-paced, four speeds | log pass; operator acceptance |
| D20I | Mini Plus compile | pass |

## Build resources (operator compiler output)
| Variant | dev19 flash | dev20 flash | SRAM | SRAM free |
|---|---:|---:|---:|---:|
| Mini | 25584 | 25648 | 1162 | 886 |
| Plus | 26220 | 26284 | 1174 | 874 |
Flash limit 30720, SRAM 2048. +64 flash each, no SRAM change. Static SRAM is not stack high-water measurement.

## Physical PTT timing, dev19 (ms)
| Test | Source | Lead setting ms | Measured lead | Dit | Final CW off to PTT off |
|---|---|---:|---:|---:|---:|
| E | computer |20|19.9355|59.9790|179.7790|
| F | computer |0|0|59.9575|179.7775|
| G | computer |50|49.9175|59.9800|179.7780|
| H | paddle |20|19.9565|59.9865|479.3920|
| I | paddle |0|0|59.9680|479.3930|
| J | paddle |50|49.9210|59.9840|479.3940|
K computer EEE: lead 19.9545, marks 59.9800/59.9570/59.9575, gaps 179.7415 twice, tail 179.7785. L paddle three dits: lead 19.9540, marks 59.9855/59.9680/59.9675, gaps 59.8820/59.8805, tail 479.3950. Single captures, analyzer 0.5 µs timestamp resolution not guaranteed absolute accuracy. Zero lead same recorded timestamp not proof of physical simultaneity.

## Null timing, dev20 (32 WPM, TX2, 20 ms lead)
| Nulls | gap µs | extra µs | expected extra µs | mean per null µs |
|---:|---:|---:|---:|---:|
|0|112325.5|0|0|—|
|9|114570.5|2245.0|2250|249.444|
|64|128306.0|15980.5|16000|249.695|
Stimulus KT4545, KT4516030945, KT4516034045 respectively. Two E echoes, no null echoes, C4/C0; dit widths ~37500 µs and tail 112363.5 µs all three. Physical measurement supports one tick per null. Genuine WinKey null delay not measured.

## Logger interoperability
N1MM original dev19 defect W1ADC 5NN instead of W1ABD 5NN1. Dev20 live normal W1ABC 5NN1 and edited W1ABD 5NN1, actual audio confirmed. Additional multiple edits correct by operator observation. Reference-derived NBE regression stimuli are included in [logger_editing.cpp](../host-tests/logger_editing.cpp).

| WriteLog | Actual echoed and audible text | W echo to idle ms | delta vs dev19 ms |
|---|---|---:|---:|
| D20D | W1ABC 5NN 1 |8951.0|+0.3|
| D20E | W1ABD 5NN 1 |8631.3|+0.4|
| D20F | W1AXX 5NN 1 |9110.6|+0.3|
| D20G | W1ABCDEF 5NN 1 |11028.8|+0.6|
| D20H | W1ABC 5NN 1 |8951.1|+0.5|
All WK1, 15 WPM, backspace edits. Serial echo timing is not direct CW edge measurement.

| Win-Test | base WPM | RST WPM | echo text |
|---|---:|---:|---|
| WT-01 |30|38|W1ABC 5NN TT1|
| WT-02 |20|28|W1ABC 5NN TT1|
| WT-03 |35|43|W1ABC 5NN TT1|
| WT-04 |45|53|W1ABC 5NN TT1|
All correct busy/idle and buffered speed restore. WT-03 final T→1 echo interval 698.0 ms vs 685.7 nominal; isolated +12.3 ms, not reproduced in WT-04. Actual CW not measured from edges. WT-01 explicit audible confirmation; subsequent operator OK accepted as collective confirmation. Win-Test edits unsent characters in its own buffer, so no Mini pointer editing test needed. Optional ECR1–9 probes not implemented, no operational failure. DXLog earlier PM11A–E passed with dev18/Bridge 0.3.35 (TCP, named pipe, virtual serial, settings/API). No claim of new dev20 DXLog test. The operator confirmed serial qualification for all four loggers; TCP was used for N1MM Logger+, named pipes for WriteLog, and all three transports for DXLog. Win-Test used virtual serial. Transport qualification involves the Bridge as well as firmware.

## Automated evidence and earlier records
The documentation checkpoint repeated both native runners against the unchanged source. Results:

| Suite | Result |
|---|---|
| Logger and pointer regression | 27/27 |
| Actual manual engine | 186/186 |
| Manual PTT lead | 30 cases passed |
| Manual host break-in | 48 combinations per pot/no-pot build, plus recovery and event tests |
| Host speed range | Pot/no-pot, both timing policies passed |
| Protocol / capability / debug | All four pot/debug combinations passed |
| GPIO production simulation | Both Mini and Plus passed |
| Other native suites | Smoke, editing, echo, echo timing, manual state machine, paddle thresholds, physical break-in logic, TX sequence and handoff, pot, profile publication, live operator edits, simulated EEPROM persistence passed |

Native tests do not measure AVR interrupt latency or real radio signal timing. See [test runner](../host-tests/run.sh) and [hardware simulation runner](../host-tests/run-hardware.sh).

Earlier prototype and acceptance evidence is retained separately. Production functional testing and the dev20 logger editing correction are complete; Mini Plus physical beta qualification remains separate. Historical chat archives and raw development records are not part of this repository. No unresolved firmware defect was identified in the completed tests.

## Firmware installation qualification (AVRDUDESS 2.20)

| Test | Result and evidence |
|---|---|
| FWU-01 | Portable execution on development PC; clean PC deferred |
| FWU-02 | Old Nano bootloader, 57600 baud; 25648 bytes written and verified, 7.15 s write, 5.34 s verify |
| FWU-03 | New bootloader deferred |
| FWU-04 | VLEAD5 and VPTT0 saved, power cycled and retained after reflash; no -D option |
| FWU-05 | 115200 baud: ten synchronization failures; firmware and saved settings intact |
| FWU-06 | Occupied port handling passed, operator confirmation |
| FWU-07 | Deliberate interruption during flash writing, successful recovery, operator confirmation |
| FWU-08 | Original incompatible firmware replaced; factory defaults observed, operator confirmation |
| FWU-09A/B | Firmware 0.9-dev20 and configuration queries correct after initial installation and recovery |
| FWU-10 | Ordinary Windows account not independently qualified |
| FWU-11 | Operational Mini update passed, operator confirmation |

The application HEX alone was programmed. No explicit chip erase, EEPROM, fuse or lock programming was requested. The standard Nano preset was sufficient. Legacy EEPROM contents were not independently inspected; preservation applies to compatible saved configuration. No RF transmission qualification was required.
