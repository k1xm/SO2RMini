// Copyright (c) 2026 Paul Young, K1XM
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for terms.

// RadioControl.h
// Radio selection and PTT interface.
// RadioTick runs in the timer ISR; other functions are called from the main context.

#ifndef RADIO_CONTROL_H
#define RADIO_CONTROL_H

#include <stdint.h>
#include "Configuration.h"

void RadioInitialize();

// Called only by Timer1 ISR after initialization.
void RadioTick();

// Publish logical requests; actual output changes occur on timer ticks.
void RadioSetTx(uint8_t radio);
void RadioSetRx(uint8_t mode);
void RadioSetPtt(bool on);
bool RadioSetConfiguration(Configuration value, bool requireIdle);
bool RadioGetPtt();


// Selected destination for subsequent requests. Old PTT can still be draining.
uint8_t RadioGetTx();
uint8_t RadioGetRx();
bool RadioGetFoot();
#endif
