// Copyright (c) 2026 Paul Young, K1XM
// SPDX-License-Identifier: BSD-3-Clause
#ifndef PADDLE_PROFILE_H
#define PADDLE_PROFILE_H
#include <stdint.h>
struct MemoryThreshold { uint8_t rule, reference; uint16_t percent; int16_t offset; };
struct MemoryTransition { uint8_t speed[2]; MemoryThreshold region[3]; };
struct PaddleProfile { uint8_t switchpoint, cancellation, retention; MemoryTransition transition[4]; };
struct ResolvedMemory { uint16_t ticks; uint8_t rule; };
constexpr uint8_t PaddleProfileBytes = 83;
bool ProfileValid(const PaddleProfile& p);
bool ProfileFactory(uint8_t id, PaddleProfile& p);
bool ProfileGet(const PaddleProfile& p, uint8_t id, int32_t& value);
bool ProfileSet(PaddleProfile& p, uint8_t id, int32_t value);
void ProfileEncode(const PaddleProfile& p, uint8_t* bytes);
bool ProfileDecode(const uint8_t* bytes, PaddleProfile& p);
ResolvedMemory ProfileResolve(const PaddleProfile& p, uint8_t transition, uint8_t speed, uint8_t effectiveSwitch, uint16_t dit, uint16_t down, uint16_t gap);
#endif
