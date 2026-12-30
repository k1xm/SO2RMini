// Copyright (c) 2026 Paul Young, K1XM
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for terms.
#ifndef MORSE_H
#define MORSE_H
#include <stdint.h>
uint8_t MorseLookup(uint8_t value);
uint8_t MorseDecode(uint8_t pattern);
#endif
