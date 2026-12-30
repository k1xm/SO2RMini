// Copyright (c) 2026 Paul Young, K1XM
// SPDX-License-Identifier: BSD-3-Clause
#ifndef WATCHDOG_H
#define WATCHDOG_H
#include <stdint.h>
#include "BuildConfig.h"
extern volatile uint8_t watchdogProgress;
void WatchdogInitialize();
void WatchdogService();
#if ENABLE_DEBUG
extern volatile uint8_t debugValue;
#endif
#endif
