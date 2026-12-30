// Copyright (c) 2026 Paul Young, K1XM
// SPDX-License-Identifier: BSD-3-Clause
#include "Watchdog.h"
#include "Hardware.h"
#include <avr/interrupt.h>
#include <avr/wdt.h>
#include <util/delay.h>

volatile uint8_t watchdogProgress;
#if ENABLE_DEBUG
volatile uint8_t debugValue;
#endif

// Called with interrupts disabled. Use adjacent STS instructions to satisfy
// the four-cycle watchdog configuration window, independent of optimization.
void WatchdogInitialize()
{
    wdt_reset();
    MCUSR &= ~_BV(WDRF);
    const uint8_t unlock = _BV(WDCE) | _BV(WDE);
    const uint8_t mode = _BV(WDIF) | _BV(WDIE) | _BV(WDP2); // 250 ms, interrupt only
    __asm__ __volatile__("sts %0, %1\n\tsts %0, %2" : : "n" (_SFR_MEM_ADDR(WDTCSR)), "r" (unlock), "r" (mode) : "memory");
}

void WatchdogService()
{
    if (watchdogProgress)
    {
        watchdogProgress = 0;
        wdt_reset();
    }
}

ISR(WDT_vect)
{
    HardwareCw(0);
    HardwarePtt(0);
    wdt_disable();
    UCSR0B = 0;
    TIMSK1 = 0;
    // Independent LED profiles are not yet supported by BuildConfig.h.
    // Keep TX selection stationary; bypass all logical radio state.
    for (uint8_t second = 0; second < 60; ++second)
    {
        HardwareRx((second & 1) ? 2 : 1);
        _delay_ms(1000);
    }
    HardwareRxRelaysOff();
    for (;;)
    {
    }
}

