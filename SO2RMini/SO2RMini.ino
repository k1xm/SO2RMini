// Copyright (c) 2026 Paul Young, K1XM
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for terms.

// SO2RMini.ino
// Application entry points.
// Initialize hardware before enabling interrupts; keep protocol processing in the foreground.

#include "Hardware.h"
#include "BuildConfig.h"
#include "SpeedPot.h"
#include "Keyer.h"
#include "KeyerProtocol.h"
#include "Configuration.h"
#include "Serial.h"
#include "Timing.h"
#include "RadioControl.h"
#include "OTRSP.h"
#include "Watchdog.h"
#include <avr/interrupt.h>

void setup()
{
    // Arduino startup may have enabled interrupts before setup().
    cli();
    HardwareInitialize();
    ConfigurationInitialize();
    KeyerInitialize();
    KeyerOperatorApply();
    RadioInitialize();
    SerialInitialize();
    TimingInitialize();
#if ENABLE_SPEED_POT
    SpeedPotInitialize();
#endif

    // All output states and interrupt sources are now initialized.
    KeyerManualService();
    WatchdogInitialize();
    sei();
}

void loop()
{
    // Foreground processing must return promptly; timing runs independently.
    ConfigurationService();
    OtrspService();
    KeyerManualService();
#if ENABLE_SPEED_POT
    SpeedPotService();
#endif
    WatchdogService();
}
