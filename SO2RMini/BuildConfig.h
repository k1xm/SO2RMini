// Copyright (c) 2026 Paul Young, K1XM
// SPDX-License-Identifier: BSD-3-Clause
#ifndef BUILD_CONFIG_H
#define BUILD_CONFIG_H

#define HW_PROTOTYPE 1
#define HW_MINI 2
#define HW_MINIPLUS 3
#define LED_NONE 0
#define LED_INDEPENDENT 1
#define LED_RELAY 2

// Select one hardware type here. HW_MINI is the public release default.
// HW_MINIPLUS selects the Mini Plus rev 2c wiring and A0 potentiometer.
// HW_PROTOTYPE is the private development board (LEDs replace relay coils).
#define HARDWARE_TYPE HW_MINI
#define ISR_DIAGNOSTIC 0 // Prototype only: D6 timing output conflicts with production paddle input.
#define ENABLE_DEBUG 0

// Override the defaults below only for modified hardware or bench testing.
// An optional three-wire pot on the Mini or prototype uses A7.
// LED_RELAY energizes K2 for RX1; use only for relay-driven indicators or tests.
#if HARDWARE_TYPE == HW_MINIPLUS
#define ENABLE_SPEED_POT 1
#define LED_TYPE LED_RELAY
#elif HARDWARE_TYPE == HW_MINI || HARDWARE_TYPE == HW_PROTOTYPE
#define ENABLE_SPEED_POT 0
#define LED_TYPE LED_NONE
#else
#error Invalid hardware type
#endif

#if ISR_DIAGNOSTIC && HARDWARE_TYPE != HW_PROTOTYPE
#error D6 is a paddle input on production hardware
#endif
#if ISR_DIAGNOSTIC != 0 && ISR_DIAGNOSTIC != 1
#error ISR_DIAGNOSTIC must be 0 or 1
#endif
#if ENABLE_SPEED_POT != 0 && ENABLE_SPEED_POT != 1
#error ENABLE_SPEED_POT must be 0 or 1
#endif
#if ENABLE_DEBUG != 0 && ENABLE_DEBUG != 1
#error ENABLE_DEBUG must be 0 or 1
#endif
#if LED_TYPE != LED_NONE && LED_TYPE != LED_RELAY
#error Independent LED pin assignments are not implemented
#endif
#endif
