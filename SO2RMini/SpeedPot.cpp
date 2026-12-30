// Copyright (c) 2026 Paul Young, K1XM
// SPDX-License-Identifier: BSD-3-Clause
#include "BuildConfig.h"
#if ENABLE_SPEED_POT
#include "SpeedPot.h"
#include "HardwareConfig.h"
#include "KeyerProtocol.h"
#include <util/atomic.h>
volatile uint16_t speedPotTicks;
static uint16_t lastSample, lastReport;
static bool converting;
static uint16_t Now()
{
    uint16_t ticks;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) { ticks = speedPotTicks; }
    return ticks;
}
void SpeedPotInitialize()
{
    ADMUX = _BV(REFS0) | SPEED_POT_ADC_CHANNEL;
    ADCSRB = 0;
    ADCSRA = _BV(ADEN) | _BV(ADPS2) | _BV(ADPS1) | _BV(ADPS0) | _BV(ADSC);
    converting = true;
}
void SpeedPotService()
{
    uint16_t now = Now();
    if (converting && !(ADCSRA & _BV(ADSC)))
    {
        KeyerPotSample(ADC);
        converting = false;
    }
    if (!converting && static_cast<uint16_t>(now - lastSample) >= 40)
    {
        lastSample = now;
        ADCSRA |= _BV(ADSC);
        converting = true;
    }
}
bool SpeedPotReport(uint8_t& value)
{
    uint16_t now = Now();
    if (static_cast<uint16_t>(now - lastReport) >= 400 && KeyerPotReport(value))
    {
        lastReport = now;
        return true;
    }
    return false;
}
#endif
