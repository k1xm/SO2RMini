// Copyright (c) 2026 Paul Young, K1XM
// SPDX-License-Identifier: BSD-3-Clause
#pragma once
#include <stdint.h>
extern volatile uint16_t speedPotTicks;
void SpeedPotInitialize();
void SpeedPotService();
bool SpeedPotReport(uint8_t& value);
