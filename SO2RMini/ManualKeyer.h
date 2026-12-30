// Copyright (c) 2026 Paul Young, K1XM
// SPDX-License-Identifier: BSD-3-Clause
#ifndef MANUAL_KEYER_H
#define MANUAL_KEYER_H
#include "PaddleMemory.h"
#include "PaddleProfile.h"
struct ManualTiming
{
    uint16_t dit, dah, gap, extension, nominal;
    PaddleThresholds normal, first;
};
struct ManualProfileTiming
{
    ResolvedMemory normal[4], first[4];
    uint8_t cancellation, retention;
};
void ManualPublishProfile(const ManualTiming& timing, const ManualProfileTiming& profile);
void ManualPublish(const ManualTiming& timing);
void ManualTick(uint8_t paddles, bool permitted, uint8_t mode, bool autoPtt, uint8_t lead, uint8_t pinConfig);
void ManualStop();
void ManualAbort(uint8_t pinConfig);
void ManualAbortTick();
void ManualAllowStart();
void ManualEchoReset();
bool ManualEchoRead(uint8_t& token);
bool ManualActive();
bool ManualSpeedReportWindow();
bool ManualDown();
bool ManualPtt();
#endif
