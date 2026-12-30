// Copyright (c) 2026 Paul Young, K1XM
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for terms.

// Serial.h
// Nonblocking UART interface for the main loop.
// No dependency on Arduino HardwareSerial.

#ifndef MINI_SERIAL_H
#define MINI_SERIAL_H

#include <stdint.h>

void SerialInitialize();
bool SerialRead(uint8_t& value);

// Returns and clears a receive fault, discarding queued RX bytes.
bool SerialFault();

// Returns false without enqueueing anything if the entire line will not fit.
bool SerialWriteLine(const char* value);

// Optional telemetry may only be staged when the TX ring is empty.
bool SerialOutputIdle();

#endif
