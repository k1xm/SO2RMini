// Copyright (c) 2026 Paul Young, K1XM
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for terms.
#ifndef KEYER_H
#define KEYER_H
#include <stdint.h>
void KeyerInitialize();
void KeyerManualService();
void KeyerManualTick(uint8_t paddles, bool permitted);
void KeyerSetPinConfig(uint8_t value);
void KeyerTick(bool permitted);
void KeyerAbort();
void KeyerClearBuffer();
void KeyerTxAbort();
void KeyerTxAbortComplete();
void KeyerAbortTick();
void KeyerTxInhibit(bool enabled);
void KeyerSetBreakMode(uint8_t value);
bool KeyerPhysicalActive();
void KeyerPhysicalStart(uint8_t paddles);
void KeyerPhysicalTick(uint8_t paddles, bool permitted);
void KeyerSetPause(bool enabled);
void KeyerSetTune(bool enabled);
bool KeyerComputerLatch();
void KeyerSetSpeed(uint8_t speed);
void KeyerCancelBufferedSpeed();
void KeyerSetSpeedRange(uint8_t minimum, uint8_t maximum);
bool KeyerAppendCommand(uint8_t value, uint8_t parameter, bool hasParameter);
void KeyerSetWeight(uint8_t value);
void KeyerSetRatio(uint8_t value);
void KeyerSetCompensation(uint8_t value);
void KeyerSetExtension(uint8_t value);
void KeyerSetManualEchoHost(bool enabled);
void KeyerSetMode(uint8_t mode);
void KeyerSetTiming(uint8_t lead, uint8_t tail);
void KeyerSetAutoPtt(bool enabled);
void KeyerSetEcho(bool early);
bool KeyerAppend(uint8_t value);
void KeyerBackspace();
void KeyerPointer(uint8_t operation, uint8_t value);
bool KeyerBusy();
bool KeyerSpeedReportWindow();
bool KeyerPtt();
bool KeyerLatch();
bool KeyerDown();
uint8_t KeyerStatus();
bool KeyerEventRead(uint8_t& value);
void KeyerEvent(uint8_t value);
void KeyerEventsEnable(bool enabled);
#endif
