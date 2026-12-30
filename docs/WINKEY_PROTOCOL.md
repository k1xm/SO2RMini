# WinKey implementation — dev20

Fixed reported revision 10 (0A hex), WK1 protocol with selected extensions. Not a full WK2 or WK3 implementation. This command-by-command table is derived from KeyerProtocol.cpp and Keyer.cpp; Opcode and parameter framing were checked against the [K1EL WinKey version 10 interface manual](https://www.k1elsystems.com/files/Winkey10.pdf); selected newer behavior is compared with the [WinKeyer3 datasheet rev 1.3](https://www.k1elsystems.com/files/WK3_Datasheet_v1.3.pdf) and physical reference traces. The Mini behavior column specifies the implementation rather than claiming exact hardware equivalence. All numbers in command examples are hexadecimal unless stated. Commands marked gated require VWKCFG1. Buffered commands and printable data require host open. No separate serial WinKey port on firmware; Bridge provides the host-facing transport.

| Opcode | Parameter bytes | Mini behavior |
|---|---:|---|
| 00 | variable | administrative, see below |
| 01 | 1 | sidetone parameter consumed, ignored |
| 02 | 1 | normal speed; zero pot/minimum; range checked |
| 03 | 1 | weight, gated |
| 04 | 2 | PTT lead/tail, gated |
| 05 | 3 | speed minimum/range; third byte ignored; not gated |
| 06 | 1 | pause/resume |
| 07 | 0 | pot report only when host open |
| 08 | 0 | byte-oriented backspace, host open |
| 09 | 1 | pin configuration, gated |
| 0A | 0 | clear computer buffer |
| 0B | 1 | tune on/off |
| 0C | 1 | HSCW speed consumed, ignored |
| 0D | 1 | Farnsworth speed consumed, ignored |
| 0E | 1 | mode; protected fields gated |
| 0F | 15 | load defaults, supported fields only |
| 10 | 1 | first extension, gated |
| 11 | 1 | compensation, gated |
| 12 | 1 | current switchpoint, gated |
| 13 | 0 | ignored |
| 14 | 1 | software paddle parameter consumed, ignored |
| 15 | 0 | status report |
| 16 | 1 or 2 | pointer control, host open |
| 17 | 1 | ratio, gated |
| 18 | 1 | buffered PTT |
| 19 | 1 | buffered timed keydown, seconds |
| 1A | 1 | buffered wait, seconds |
| 1B | 0 | merge following characters |
| 1C | 1 | buffered speed |
| 1D | 1 | buffered HSCW speed consumed, ignored |
| 1E | 0 | restore normal speed |
| 1F | 0 | buffered no-op |

## Administrative 00 subcommands
00 consumes one additional byte, ignored; 01 resets/aborts; 02 opens host, reports 0A; 03 closes and aborts, restores operator configuration; 04 echoes next byte; 05 and 09 return zero; 06 returns speed setting; 0A/0B mode selection accepted as no-ops; 0D discards next 256 bytes (not EEPROM programming); 0E/0F consume one additional byte and ignore. Other subcommands ignored. Host close is deliberately an abort. No WK3-only functionality is claimed. In version 10, diagnostic administrative commands expose internal state/calibration; the Mini only provides the limited replies listed here.

Mode: bit 0 shortens computer word-space token from four to three dits; bit 2 computer echo; bit 3 paddle reversal; bits 4–5 manual mode; bit 6 manual echo. With VWKCFG0, host mode changes preserve operator mode/reversal and accept bits 0,2,6. Pin config bit 0 auto PTT, bits 4–5 hang, bits 6–7 Ultimatic priority. Other pin/mode functions are not assumed implemented. Load defaults 0F consumes 15 bytes: mode, speed, sidetone (ignored), weight, lead, tail, min, range, extension, compensation, Farnsworth (ignored), switchpoint, ratio, pin config, final byte ignored. Speed/range always applied subject to validation; protected fields only when enabled. 12 values 0–9 map to 50, 10–90 accepted, higher ignored; current switchpoint affects profile rules using that reference; numeric profile ID 2 uses it by default.

Status C0 idle, C4 busy, C6 busy/manual break-in, C2 manual break-in after clear; bit 0 flow control, bit 3 timed keydown, bit 4 paused or waiting. Pot reports 80–BF while host open, offset from negotiated minimum; no-pot solicited report 80. Host pot span is capped at 63 WPM, standalone pot and fixed-speed range can extend to 99 WPM. The status keydown bit indicates buffered timed keydown, not ordinary marks or immediate tune. Late echo default: ordinary character after final mark plus adjusted element gap, leaving two nominal dits before next mark. Early echo at first mark after lead. Spaces and merge have special rules. Echo timing is not PTT completion. Manual ownership rejects new buffered messages until recovery, not deferred transmission. Manual and computer echo independent. Lowercase Morse is accepted; punctuation aliases are implementation-specific (Morse.cpp), `|` half-space; unsupported printable tokens may be silent. No sidetone generator, software paddle, Farnsworth or full administrative EEPROM support.

## Editing and buffer
128 raw-byte circular buffer. XOFF at 96 pending bytes, XON at 31 or fewer. Parameters occupy bytes; a pending 1C or 1A pair occupies two raw positions. Dev20 advances the effective message origin by one when each complete speed or wait pair executes; ordinary characters and merge do not adjust origin. Do not edit committed bytes. 16 00 resets origin only when queue empty; 16 01 nn selects existing pending byte (zero-based relative to effective origin); 16 02 nn repositions append pointer without truncating valid suffix; writes inside suffix replace bytes, at end extend. Out-of-range append clamps to valid end, invalid overwrite rejected. Invalid origins and committed targets rejected. 16 03 nn inserts nn silent null bytes using current mode. Backspace removes pending raw bytes; do not assume it removes an entire semantic command. Reference WK3 stale data exposure is intentionally not reproduced.

### Worked examples (hex bytes)
Use host open and clear before each example; pause (`06 01`) to keep data pending and resume (`06 00`) after edits.

- `16 00 16 02 00 41 42 43 44 45 46 47 16 01 05 58 16 02 07` → ABCDEXG (NBE2).
- Same sequence with `1C 20` before ABCDEFG and append pointer 09 → ABCXEFG (NBE3; pending speed counts two).
- `16 00 16 02 00 41 42 43 44 45 46 47 16 02 03` → ABCDEFG (NBE11; no truncation).
- `16 00 16 02 00 41 42 43 44 45 16 02 14 58` → ABCDEX (safe clamp; NBE4 reference output agrees, internal reference behavior not established).

Live N1MM replay (not paused): clear, `16 00 16 02 00 1C 20 57 31 41 42 43 16 03 09 20 35 4E 4E 31`. After W echo and before 1 echo, `16 01 05 16 03 01 16 02 14`, then `16 01 05 44 16 02 14`. Expected W1ABD 5NN1. The executed speed pair shifts effective origin by one; position 05 now selects C, not B. The append pointer preserves the final 1. With two executed speed pairs use overwrite 06 and append 15. Physical WK3 and live Mini tests support the first edit; two-speed Mini replay is automated. See [native regression source](../host-tests/logger_editing.cpp) and [qualification results](QUALIFICATION_DEV20.md) for the NBE regression evidence. Nulls consume one 250 µs scheduler tick each; nine measured +2.245 ms, 64 +15.9805 ms. No null echoes. This is Mini behavior, not a measured genuine WinKey null delay.

## Compatibility notes for host developers

* The firmware reports revision 10 even though selected editing behavior was established against a physical WK3. The original WK1 command framing is recognized; reporting revision 10 does not imply support for all later facilities.
* Unlike the 32-byte FIFO described for WinKey version 10, this implementation has a 128-byte raw queue with its own high/low flow-control thresholds. Respect XOFF, and distinguish it from physical PTT.
* The Mini routes CW/PTT through OTRSP radio selection, not WinKey-specific output pin selection or a second key output controlled by WinKey. No sidetone generator or standalone WinKey message memory is exposed through this emulation.
* Host initialization and mode changes do not save persistent configuration. Host close restores the user's operator configuration. With logger timing control disabled (VWKCFG0), speed, speed range, word-space option and echo controls still work; operator timing, paddle reversal and mode, automatic PTT, lead/tail, hang and priority are protected from host parameter commands. Immediate tune and buffered PTT remain host commands, not saved settings.
* Both logger editing patterns are supported: N1MM pointer edits and WriteLog backspaces. Character-paced Win-Test and DXLog may edit in the host before sending bytes, so such edits need no Mini buffer modification.
* A malformed or late buffer edit cannot change an already committed character. Do not assume out-of-bounds access to old ring contents, even if a particular reference keyer exposes them. Long streams should reset the message origin at an empty queue; it becomes invalid if the effective message extent exceeds 383 bytes.
* WK3-specific extended configuration, standalone memory and EEPROM transfer features are not implemented. Compatibility with all possible administrative sequences or all WinKey firmware revisions is not claimed.
