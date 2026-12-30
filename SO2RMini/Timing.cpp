// Copyright (c) 2026 Paul Young, K1XM
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for terms.

// Timing.cpp
// Timer1 provides the common radio-control timebase.
// Arduino Timer0 timing services are deliberately disabled.

#include "BuildConfig.h"
#include "Timing.h"
#include "Watchdog.h"
#include "RadioControl.h"
#include <avr/io.h>
#include <avr/interrupt.h>
#if ENABLE_SPEED_POT
#include "SpeedPot.h"
#endif

void TimingInitialize()
{
#if ISR_DIAGNOSTIC
    PORTD &= ~_BV(PD6);
    DDRD |= _BV(PD6);
#endif
    // Disable Arduino timekeeping; millis(), micros() and delay() are unavailable.
    TIMSK0 = 0;
    TCCR0A = 0;
    TCCR0B = 0;

    // CTC: 16 MHz / 8 / (499 + 1) = 4000 interrupts per second.
    TCCR1A = 0;
    TCCR1B = 0;
    TCNT1 = 0;
    OCR1A = 499;

    // Clear a pending compare flag before enabling the interrupt.
    TIFR1 = _BV(OCF1A);
    TIMSK1 = _BV(OCIE1A);
    TCCR1B = _BV(WGM12) | _BV(CS11);

    // Timer2 is unused in this build.
    TIMSK2 = 0;
    TCCR2A = 0;
    TCCR2B = 0;
}

// Keep this path bounded; no serial processing or hardware waits here.
ISR(TIMER1_COMPA_vect)
{
#if ISR_DIAGNOSTIC
    PORTD |= _BV(PD6);
#endif
    RadioTick();
#if ENABLE_SPEED_POT
    ++speedPotTicks;
#endif
    watchdogProgress = 1;
#if ISR_DIAGNOSTIC
    PORTD &= ~_BV(PD6);
#endif
}
