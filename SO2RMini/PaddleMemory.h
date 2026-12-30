// Copyright (c) 2026 Paul Young, K1XM
// SPDX-License-Identifier: BSD-3-Clause
#ifndef PADDLE_MEMORY_H
#define PADDLE_MEMORY_H
#include <stdint.h>
struct PaddleSettings
{
    uint8_t profile, switchpoint;
    uint16_t threshold[8]; // DD low/mid/high, HH low/mid/high, DH, HD
    uint8_t transition[4]; // DD first/second, HH first/second
};
struct PaddleThresholds { uint16_t dd, dh, hd, hh; };
PaddleSettings PaddleDefaults();
bool PaddleValueValid(uint16_t value);
bool PaddleSettingsValid(const PaddleSettings& value);
void PaddleSetSwitch(uint8_t value);
void PaddleRestoreSwitch(uint8_t value);
uint8_t PaddleCurrentSwitch();
PaddleThresholds PaddleCalculate(const PaddleSettings& p, uint8_t currentSwitch, uint8_t wpm, uint16_t dit, uint16_t ditDown, uint16_t dahDown, uint16_t ditGap, uint16_t dahGap);
#endif
