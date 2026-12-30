// Copyright (c) 2026 Paul Young, K1XM
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for terms.

// HardwareConfig.h
// Hardware pin assignments and provisional timing constants.
// This profile is specific to the 16 MHz ATmega328P.

#ifndef HARDWARE_CONFIG_H
#define HARDWARE_CONFIG_H

#include "BuildConfig.h"
#include <avr/io.h>

#if !defined(__AVR_ATmega328P__) || F_CPU != 16000000UL
#error Select ATmega328P Nano at 16 MHz
#endif

// GPIO masks and register aliases are resolved at compile time.
#if HARDWARE_TYPE == HW_PROTOTYPE
#define CW_PORT PORTB
#define RX_PORT PORTD
#define TX_PORT PORTD
#define PADDLE_PIN PINB
constexpr uint8_t CW1_MASK = _BV(PB1);
constexpr uint8_t CW2_MASK = _BV(PB2);
constexpr uint8_t PTT1_MASK = _BV(PD2);
constexpr uint8_t PTT2_MASK = _BV(PD3);
constexpr uint8_t TX_MASK = _BV(PD4);
constexpr uint8_t K1_MASK = _BV(PD7);
constexpr uint8_t K2_MASK = _BV(PD5);
constexpr uint8_t DIT_MASK = _BV(PB3);
constexpr uint8_t DAH_MASK = _BV(PB4);
constexpr uint8_t OUTPUT_D = PTT1_MASK | PTT2_MASK | TX_MASK | K1_MASK | K2_MASK;
constexpr uint8_t OUTPUT_B = CW1_MASK | CW2_MASK | _BV(PB5);
constexpr uint8_t INPUT_B = _BV(PB0) | DIT_MASK | DAH_MASK;
constexpr uint8_t INPUT_D = 0;
#else
// Original Mini rev 1.0.3 and Mini Plus rev 2c share digital wiring.
#define CW_PORT PORTD
#define RX_PORT PORTB
#define TX_PORT PORTB
#define PADDLE_PIN PIND
constexpr uint8_t CW1_MASK = _BV(PD5);
constexpr uint8_t CW2_MASK = _BV(PD4);
constexpr uint8_t PTT1_MASK = _BV(PD3);
constexpr uint8_t PTT2_MASK = _BV(PD2);
constexpr uint8_t TX_MASK = _BV(PB3);
constexpr uint8_t K1_MASK = _BV(PB1);
constexpr uint8_t K2_MASK = _BV(PB2);
// Production Mini and Mini Plus paddle inputs.
// Some versions of the schematic incorrectly label the
// tip of the paddle connector as DAH.
// Normal operation is tip = dit, ring = dah.
constexpr uint8_t DIT_MASK = _BV(PD6);
constexpr uint8_t DAH_MASK = _BV(PD7);
constexpr uint8_t OUTPUT_D = PTT1_MASK | PTT2_MASK | CW1_MASK | CW2_MASK;
constexpr uint8_t OUTPUT_B = TX_MASK | K1_MASK | K2_MASK | _BV(PB5);
constexpr uint8_t INPUT_B = _BV(PB0);
constexpr uint8_t INPUT_D = DIT_MASK | DAH_MASK;
#endif
constexpr uint8_t SPEED_POT_ADC_CHANNEL = (HARDWARE_TYPE == HW_MINIPLUS) ? 0 : 7;

// Set true only for relay-driven RX LEDs requiring K2 energized on RX1.
constexpr bool RELAY_DRIVEN_RX_LEDS = (LED_TYPE == LED_RELAY);

// Timing constants use 250 us ticks; 80 ticks = 20 ms, 20 ticks = 5 ms.
constexpr uint8_t RELAY_SETTLE_TICKS = 80; // 20 ms; G6K operate/release margin, including bounce and coil suppression
constexpr uint8_t FOOT_DEBOUNCE_TICKS = 20;
#endif
