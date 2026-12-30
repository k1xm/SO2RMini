# OTRSP implementation reference — API 1, dev20

Source: OTRSP.cpp, Configuration.cpp, RadioControl.cpp, KeyerProtocol.cpp. This is the implemented firmware dispatch surface. The reference protocol is [OTRSP version 0.9 (19 March 2022)](https://www.k1xm.org/OTRSP/OTRSP_Protocol.pdf). It is the Mini-side serial API, not the separate logger-facing transports implemented by the Bridge.

38400 8N1; uppercase ASCII; CR terminates; 15 characters maximum excluding CR. Control characters other than CR are ignored; overlength/non-ASCII frames discarded. Unrecognized queries normally echo unchanged; unrecognized setters are ignored. Malformed recognized operator/profile command families may be consumed without a reply. The query `?` alone echoes `?`. Setters generally silent; query to verify. Events begin `$`; subscriptions default off. Serial faults cancel host PTT, abort keyer and reset tunnel parser.

| Command / query | Meaning |
|---|---|
| TX1, TX2, ?TX | logical TX selection; query reports requested selection, not relay-settled state |
| RX1, RX2, RX1S, RX2S, RX1R, RX2R, ?RX | logical receive selection; query reports requested mode, not temporary latch routing |
| X0/1, ?X | accepted host PTT |
| ?NAME, ?FW | SO2R Mini; 0.9-dev20 |
| ETX0/1, ?ETX; ERX0/1, ?ERX | logical state event subscriptions, initial snapshot on enable |
| ?CR0, ECR00/01, ?ECR0 | debounced footswitch state and event enable; initial snapshot |
| MAP11/12/21/22, ?MAP1/2 | logical to physical mapping, idle guard; default 1→1, 2→2 |
| VLATCH0/1, ?VLATCH | opposite receive during computer sending or host PTT; default 0 |
| VECHO0/1, ?VECHO | late/early computer echo; default 0 |
| VBREAK0/1, ?VBREAK | paddle takeover compatibility policy (0) or remembered takeover (1); default 0 |
| VINITTX1/2, ?VINITTX | startup TX; default 1 |
| VINITRX1/2/1S/2S, ?VINITRX | startup RX; default RX1 |
| VWKCFG0/1, ?VWKCFG | host timing override permission; default 0 |
| ?VAPI, ?VCAP | VAPI1; eight hex capability digits, bit 0 speed pot (Mini 0, Plus 1) |
| ?VWPM | VWPMnnS, normal speed, P pot/L logger/M preset |
| EVWPM0/1, ?EVWPM | speed events, coalesced at safe idle or a guarded reporting window |
| KT followed by 1–6 uppercase hex byte pairs (maximum: KT plus 12 hex digits plus CR) | binary WinKey stream, parameters may cross frames; whole frame validated before dispatch |
| ?KT | KT |
| EKT0/1, ?EKT | tunnel output enable; $KTxx events, disabled by default; suppressed events discarded |
| VDBG0–255, ?VDBG | only debug builds; inert value, absent in release |
| VSAVE | save general RAM configuration and selected profile ID |
| VRESTORE | reload saved configuration and startup profile, idle guard |
| VRESET, ?VRESET | factory reset with idle guard, reply after persistence; query returns VRESET; no reset |
| VPROFILE0–6, ?VPROFILE | load active profile into RAM |
| ?VPSTART, VPSAVE | query/save startup profile ID only |
| VMSAVE0/1 | save active timing into custom slot |
| VMPnnvalue, ?VMPnn, ?VMPppnn | edit/read active field, read stored profile pp field nn |

## Comparison with the published OTRSP protocol

| Standard function | Mini implementation / difference |
|---|---|
| TX, RX and event subscriptions | Two logical radios; both stereo suffixes supported; reverse stereo requests use ordinary stereo routing. Queries/events show the selected logical/requested mode rather than guaranteeing completed relay handoff. |
| NAME, FW | Read-only queries return bare name/version, without NAME or FW prefix. Setters ignored. |
| MAP | Only logical 1/2 to physical 1/2. Duplicate mappings are allowed and make both logical selections address one physical radio. |
| CR, ECR | Footswitch index 0 only; no setter. |
| X | Implemented on Mini serial for PTT command requests; not a report of physical CW/PTT or footswitch state. |
| AUX, BAND, MODE | Not implemented. Logger probes/setters may be ignored. |
| EAB / AB | Standard abort notification not implemented; interrupted WinKey sending is signalled through WinKey status and locally interlocked. |
| Voice-keyer extension | KR, KS, KP, KA, EKR, EKP not implemented. |
| Extended multi-radio/multi-operator controls | PH, EPH and extended radio identifiers not implemented. |
| Transport / framing | Mini uses 38400 baud, 8N1 and printable ASCII, not a direct 9600-baud OTRSP port. The separate Bridge adapts logger transports. Hardware DTR/RTS are not CW/PTT inputs to this firmware. |
| KT/EKT and V/EVWPM commands | Mini extensions, not part of OTRSP 0.9. |

The Win-Test AUX and ECR1–9 probes were observed without operational failure. This comparison is based on the published specification and source, not a separate conformance certification.

## Persistence and synchronization

 MAP, VRESTORE and VRESET require idle radio/keyer state, including no held footswitch or relay settling. General configuration setters are RAM-only until VSAVE. Event enables and TX/RX/X selections are not saved as startup settings. Profile saves are separate. EEPROM format 9 uses independent CRC records (26 bytes general, two 86-byte custom profiles). Invalid records initialize defaults, not transactional recovery. VSAVE, VPSAVE and VMSAVE schedule asynchronous EEPROM updates without a completion reply; allow writes to finish before removing power. VRESET resets general settings and both custom profiles, then replies only after saving. VRESTORE restores saved configuration and selects the stored startup profile; it does not undo a saved custom profile. Other protocol operations continue in command order unless delayed by reset or UART backpressure. TX changes may require the old PTT tail and relay settling before new keying starts.

## Operator fields
Each setter takes a decimal suffix; query with `?` plus name. Readback is operator RAM configuration, not necessarily the effective host override. Host-open speed/range handling can differ from standalone settings.

| Name | Range | Factory | Meaning |
|---|---|---|---|
| VSPEED | 5–99 | 20 | standalone WPM |
| VMODE | 0–3 | 0 | B/A/Ultimatic/bug |
| VREVERSE | 0–1 | 0 | paddle reversal |
| VUPRI | 0–3 | 0 | recent/dah/dit/dah |
| VWEIGHT | 10–90 | 50 | weight percent |
| VRATIO | 33–66 | 50 | dah ratio = 3 × value / 50 |
| VCOMP | 0–255 | 0 | compensation ms |
| VEXT | 0–255 | 0 | first extension ms |
| VPTT | 0–1 | 1 | automatic PTT |
| VLEAD | 0–255 | 2 | 10 ms units |
| VTAIL | 0–255 | 0 | additional computer tail, 10 ms |
| VHANG | 0–3 | 0 | manual hang selection |
| VMINSPD | 5–99 | 5 | standalone minimum |
| VSPDRNG | 0–94 | 94 | standalone range |

## Profile field encoding
IDs 00 switchpoint 10–90, 01 cancellation 0/1, 02 retention 0/1. Four transition blocks start at 10 (dit→dit), 24 (dit→dah), 38 (dah→dit), 52 (dah→dah). Each block has two speed boundaries (0 disabled or 5–99, ordered if both nonzero), then three groups of four fields: rule 0–3, reference 0–4, percent 0–400, signed offset −32768..32767 in 0.1 ms. The groups correspond to low/middle/high speed regions. See PADDLE_TIMING.md. Example ?VMP10 reads active first boundary; ?VMP0410 reads factory profile 4 field 10. VMP1021 sets active first boundary to 21. Invalid fields/ranges are ignored. Disable one boundary before changing crossing boundaries. VMSAVE does not select the destination slot. VSAVE does not copy active timing into a slot.

## Example: open the keyer directly on the Mini serial port

Each displayed line is a separate CR-terminated command. Use a serial utility configured for 38400 8N1, without the Bridge connected. Keep the station in a non-transmitting test configuration.

```text
?FW
?VAPI
?VCAP
EKT1
KT0002
KT0A
KT0214
TX1
RX1
KT15
KT4545
```

Expected idle/open responses include `0.9-dev20`, `VAPI1`, the hardware capability mask, `$KT0A` (WinKey revision 10), and `$KTC0`. The test text EE produces busy, two character echoes when echo is enabled (default after reset), then idle. `KT0003` closes the host session; `EKT0` disables tunneled output. The tunnel is a continuous binary stream: for example `KT02` followed by `KT14` is the same WinKey speed command as `KT0214`.

Example of volatile configuration: `VLEAD5` changes lead to 50 ms; `?VLEAD` reads the current setting. Issue `VSAVE` to keep it at the next startup, or `VRESTORE` at idle to recover the previous saved value. A normal logger timing command is not an EEPROM write.
