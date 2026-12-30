# Paddle profiles and timing — dev20

Source: PaddleProfile.cpp, ManualKeyer.cpp, Keyer.cpp. Profiles are memory rules, independent of Iambic A/B, Ultimatic and bug selection. One shared engine. Nominal dit D = 1200/WPM ms, rounded to the nearest 250 µs tick using a lookup table. With W weight, R = 3 × ratio/50, C compensation ms and F first extension ms, A = D(W−50)/50+C. Dit D+A; dah RD+A; intra-element gap D−A; letter gap 3D−A; word gap 7D−A (normal spacing; host mode bit 0 shortens the added computer word space by one dit). A is clamped to keep dit/gap positive; ratio and weighting contributions are rounded to ticks before compensation. F extends first mark without shortening gap. Computer tail normally 2D + adjusted gap + configured tail; manual hang (7+2^n)D, bug manual dah (6+2^n)D. Lead and tail units 10 ms. These are source-derived formulas, not exact universal WinKey rounding claims.

| Profile | Same-paddle memory | Opposite-paddle memory | Evidence |
|---|---|---|---|
| 2 WinKey | cycle boundary | 2D × switchpoint/100, default 50 | physical WK2/WK3 reference at selected settings; extreme behavior uncharacterized |
| 3 Accu-Keyer | cycle boundary | immediate | TDK physical measurements; Accu-Keyer circuit-derived model, not physical equivalence |
| 4 YCCC SO2R Box | dit ≤20 WPM full gap, 21–41 half gap, ≥42 boundary; dah ≤39 full gap, 40–43 half gap, ≥44 boundary | immediate | original PIC source-derived thresholds |
| 5 CMOS | cycle boundary | dit→dah immediate, dah→dit 33% of actual mark | K3NG-derived, not physical CMOS verification |
| 6 Curtis | cycle boundary minus 8 ms | immediate | operator-reported physical comparison; raw quantitative captures not recovered here |
| 0/1 custom | saved user rules | saved user rules | factory initialization copies profile 2 |

Factory cancellation=1 except YCCC SO2R Box=0; retention=1 for WinKey and Curtis, otherwise 0. Cancellation applies in Iambic A: policy 1 clears remembered released paddles at the cycle boundary if both were held at element entry; policy 0 uses the alternate squeeze-release rule. Retention uses the physical opposite paddle when both requests were present; Iambic A conditions apply. Boundary selection also samples held paddles. Boundary sampling is independent of earlier memory rules. Profiles do not reproduce every historical keyer quirk. Curtis is an approximate model; no exact quantitative equivalence is claimed.

## Generic threshold calculation
For each of four transitions, choose region by speed: high if second boundary enabled and reached; else middle if first enabled and reached; else low. Reference 0 nominal dit from start, 1 actual mark from start, 2 gap from mark end, 3 complete mark+gap from start, 4 switchpoint (2D × S/100) from start. Multiply reference duration by percent/100, add signed offset (0.1 ms), round upward to ticks and clamp to cycle. Reference 2 adds actual mark duration. First-element extension is included in actual first mark. Rule 0 no early memory, 1 level at/after threshold, 2 new press at/after threshold, 3 new press before threshold or level at/after threshold. Selection boundary still samples physical paddles. See OTRSP_PROTOCOL.md for fields and saving. At 20 WPM, nominal D=60 ms, default WinKey opposite threshold 60 ms; CMOS dah→dit threshold 59.4 ms before quantization. These examples are calculated, not new measurements.

## Worked thresholds (milliseconds from logical element start)

The following examples use unweighted nominal timing (50% weight, 3:1 ratio, zero compensation and extension), default switchpoint 50. Values are rounded to 0.25 ms using the firmware's timing table and threshold calculation. A held paddle at the end of a cycle can still select the next element even if no early memory was captured.

| WPM | Profile | dit→dit | dit→dah | dah→dit | dah→dah |
|---:|---|---:|---:|---:|---:|
|20|WinKey|120|60|60|240|
|20|Accu-Keyer|120|0|0|240|
|20|YCCC SO2R Box|60|0|0|180|
|20|CMOS|120|0|59.5|240|
|20|Curtis|112|0|0|232|
|40|WinKey|60|30|30|120|
|40|Accu-Keyer|60|0|0|120|
|40|YCCC SO2R Box|45|0|0|105|
|40|CMOS|60|0|29.75|120|
|40|Curtis|52|0|0|112|

For example, at 20 WPM a brief new dit closure during the gap after a dit will be remembered by the YCCC SO2R Box profile starting at 60 ms, or by the Curtis profile starting at 112 ms; the WinKey profile requires the cycle boundary at 120 ms. A short opposite-paddle closure during the first 30 ms of a dit is remembered by the Accu-Keyer profile but not the default WinKey profile. These descriptions assume cancellation/retention conditions do not subsequently remove or add memory.

Memory timing starts when the logical element is committed, including any PTT lead interval; the first physical mark may therefore start later. Memory isn't a change to transmitted element length. Selection and timing are snapshotted per element; edits do not retroactively change an element already in progress.

See [qualification evidence](QUALIFICATION_DEV20.md) and the [manual engine regression tests](../host-tests/profile_stage3.cpp). Native manual engine 186/186 reconstructed/synthetic cases are not new physical replay or AVR latency measurements. Historical Curtis quantitative captures were not recovered; the table above is calculated from the implementation.
