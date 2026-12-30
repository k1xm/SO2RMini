// Copyright (c) 2026 Paul Young, K1XM
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for terms.
#ifndef KEYER_PROTOCOL_H
#define KEYER_PROTOCOL_H
#include <stdint.h>
void KeyerProtocolByte(uint8_t value);
void KeyerProtocolResetParser();
void KeyerPotSample(uint16_t adc);
bool KeyerPotReport(uint8_t& value);
uint8_t KeyerNormalSpeed(char& source);
void KeyerOperatorApply();
void KeyerOperatorEdit(uint8_t field, uint8_t value);
#endif
