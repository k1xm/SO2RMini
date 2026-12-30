# Hardware and firmware pin assignments — dev20

| Signal | Prototype | Original Mini rev 1.0.3 | Mini Plus rev 2c |
|---|---|---|---|
| CW1 | D9 | D5 | D5 |
| CW2 | D10 | D4 | D4 |
| PTT1 | D2 | D3 | D3 |
| PTT2 | D3 | D2 | D2 |
| K1 | D7 | D9 | D9 |
| K2 | D5 | D10 | D10 |
| K3 TX | D4 | D11 | D11 |
| Dit | D11 | D6 | D6 |
| Dah | D12 | D7 | D7 |
| Foot | D8 | D8 | D8 |
| Pot | A7 optional | A7 optional | A0 |

Active-high outputs, active-low inputs with pull-ups. D13 off. 16 MHz ATmega328P; 250 us timer, 20 ms relay settle, 5 ms foot debounce. D6 ISR diagnostics prototype only. Mini Plus LED_RELAY uses K2 on for RX1; RX2 K1 on only; stereo both on. Original Mini RX1 both off. Watchdog final shutdown both coils off. Sources: [Mini rev 1.0.3](https://nn1c.org/wp-content/uploads/2019/11/SO2RMiniSchematic.pdf), [Mini Plus rev 2c](https://fkurz.net/ham/so2rminiplus/so2r-miniplus-schematic-rev2.pdf). The production paddle assignments were corrected in dev17 and subsequently tested in normal hand sending. Mini Plus physical qualification is separate.

Some versions of the schematic incorrectly label the tip of the paddle connector as DAH. Normal operation is tip = dit, ring = dah.

The original Mini hardware was developed by NN1C; the Mini Plus by DJ5CW. The default public build is HW_MINI; HW_MINIPLUS selects the Plus speed pot and relay LED behavior. The prototype pinout is supplied solely to help reproduce the existing bench tests.

For station connector wiring see Appendix B of the [user manual](SO2R-Mini-User-Manual-0.9.pdf). Both microphone tip and sleeve are switched; ring is unused on every microphone connector. The sleeve is microphone ground rather than general signal ground. The two radio microphone grounds are not joined by the Mini microphone switching circuit.
