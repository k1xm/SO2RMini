// Copyright (c) 2026 Paul Young, K1XM
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for terms.

// Serial.cpp
// Interrupt-driven UART with single-producer/single-consumer rings.
// The main loop parses commands; ISRs only transfer bytes.

#include "Serial.h"
#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/atomic.h>
#include <string.h>

// One slot in each power-of-two ring is reserved to distinguish full from empty.
static uint8_t rx[64], tx[128];

// RX ISR owns rxHead; foreground owns rxTail. TX ownership is reversed.
// Eight-bit index accesses are atomic on the AVR.
static volatile uint8_t rxHead, rxTail, txHead, txTail;
static volatile bool fault;

void SerialInitialize()
{
    UCSR0B = 0;
    UCSR0A = 0;

    // Normal speed: 16 MHz / (16 * (25 + 1)) is approximately 38400 baud.
    UBRR0 = 25;
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
    UCSR0B = _BV(RXEN0) | _BV(TXEN0) | _BV(RXCIE0);
}

ISR(USART_RX_vect)
{
    // Read status before UDR0 to associate error flags with the received byte.
    uint8_t status = UCSR0A;
    uint8_t value = UDR0;
    uint8_t next = (rxHead + 1) & 63;
    if (next == rxTail || (status & (_BV(FE0) | _BV(DOR0) | _BV(UPE0))))
    {
        // Drop the byte on overflow or hardware error; foreground resynchronizes.
        fault = true;
    }
    else
    {
        rx[rxHead] = value;
        rxHead = next;
    }

}

ISR(USART_UDRE_vect)
{
    if (txHead == txTail)
    {
        // Stop empty-register interrupts until foreground publishes more data.
        UCSR0B &= ~_BV(UDRIE0);
    }
    else
    {
        UDR0 = tx[txTail];

        txTail = (txTail + 1) & 127;
    }

}

bool SerialFault()
{
    bool result;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
    {
        // Consume the fault and discard queued input as one atomic operation.
        result = fault;
        if (fault)
        {
            rxTail = rxHead;
            fault = false;
        }
    }
    return result;
}

bool SerialRead(uint8_t& value)
{
    if (rxTail == rxHead)
    {
        return false;
    }
    value = rx[rxTail];
    rxTail = (rxTail + 1) & 63;
    return true;
}

bool SerialOutputIdle()
{
    return txHead == txTail;
}

bool SerialWriteLine(const char* value)
{
    // Reserve space for the complete line including CR; never enqueue a partial reply.
    uint8_t length = strlen(value) + 1;
    if (((txTail - txHead - 1) & 127) < length)
    {
        return false;
    }

    // Fill unpublished slots with interrupts enabled.
    uint8_t head = txHead;
    while (*value)
    {
        tx[head] = *value++;
        head = (head + 1) & 127;
    }
    tx[head] = '\r';
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
    {
        // Publish the completed line and enable its consumer atomically.
        txHead = (head + 1) & 127;
        UCSR0B |= _BV(UDRIE0);
    }
    return true;
}

