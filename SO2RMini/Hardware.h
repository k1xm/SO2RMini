// Copyright (c) 2026 Paul Young, K1XM
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for terms.

// Hardware.h
// GPIO operations.
// After initialization, radio output writes belong to the timer ISR, except for atomic shutdown.

#ifndef HARDWARE_H
#define HARDWARE_H

#include "HardwareConfig.h"

static inline void HardwareInitialize()
{
    // Clear output latches before enabling drivers to avoid startup pulses.
    PORTD &= ~OUTPUT_D;
    PORTB &= ~OUTPUT_B;
    DDRD = (DDRD | OUTPUT_D) & ~INPUT_D;
    DDRB = (DDRB | OUTPUT_B) & ~INPUT_B;

    // Enable pull-ups only on the active-low input pins.
    PORTB |= INPUT_B;
    PORTD |= INPUT_D;
}

static inline uint8_t HardwarePaddles()
{
    uint8_t pins = PADDLE_PIN;
    return (!(pins & DIT_MASK) ? 1 : 0) | (!(pins & DAH_MASK) ? 2 : 0);
}

static inline bool HardwarePaddleDown()
{
    return (PADDLE_PIN & (DIT_MASK | DAH_MASK)) != (DIT_MASK | DAH_MASK);
}

static inline bool HardwareFootDown()
{
    return !(PINB & _BV(PB0));
}

// Radio 0 disables both PTT outputs; a single port write selects at most one.
static inline void HardwarePtt(uint8_t radio)
{
    PORTD = (PORTD & ~(PTT1_MASK | PTT2_MASK)) | (radio == 1 ? PTT1_MASK : radio == 2 ? PTT2_MASK : 0);
}

static inline void HardwareCw(uint8_t radio)
{
    CW_PORT = (CW_PORT & ~(CW1_MASK | CW2_MASK)) | (radio == 1 ? CW1_MASK : radio == 2 ? CW2_MASK : 0);
}

static inline void HardwareTx(uint8_t radio)
{
    if (radio == 2)
    {
        TX_PORT |= TX_MASK;
    }
    else
    {
        TX_PORT &= ~TX_MASK;
    }

}

// Physical receive selection: 1 = radio 1, 2 = radio 2, 3 = stereo.
static inline void HardwareRx(uint8_t mode)
{
    uint8_t mask = 0;
    if (mode != 1)
    {
        mask |= K1_MASK; // K1
    }
    if (mode == 3 || (mode == 1 && RELAY_DRIVEN_RX_LEDS))
    {
        mask |= K2_MASK; // K2
    }
    RX_PORT = (RX_PORT & ~(K2_MASK | K1_MASK)) | mask;
}

// Force both coils off, independent of the RX1 LED policy.
static inline void HardwareRxRelaysOff()
{
    RX_PORT &= ~(K1_MASK | K2_MASK);
}
#endif
