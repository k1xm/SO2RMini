// Copyright (c) 2026 Paul Young, K1XM
// SPDX-License-Identifier: BSD-3-Clause
// Measure the echo deadline in the timer model, not PC or UART latency.
#include "Keyer.h"
#include "KeyerProtocol.h"
#include <cassert>
#include <cstdio>

static void Tick(int count = 1)
{
    while (count--)
    {
        KeyerTick(true);
    }
}

static bool Echo(uint8_t character)
{
    bool found = false;
    uint8_t value;
    while (KeyerEventRead(value))
    {
        if (value == character)
        {
            assert(!found);
            found = true;
        }
        else
        {
            assert(value >= 128);
        }
    }
    return found;
}

static void SetSpeed(uint8_t speed)
{
    KeyerProtocolByte(2);
    KeyerProtocolByte(speed);
}

static void Late(int dit)
{
    // The first character must have entirely finished before its echo.
    KeyerProtocolByte('T');
    Tick();
    assert(KeyerDown() && !Echo('T'));
    Tick(3 * dit - 1);
    assert(KeyerDown() && !Echo('T'));
    Tick();
    assert(!KeyerDown() && !Echo('T'));
    Tick(dit - 1);
    assert(!KeyerDown() && !Echo('T'));
    Tick();
    assert(!KeyerDown() && Echo('T'));

    // Emulate a logger responding to the echo with 1.5 dits of latency.
    // The next mark must still start at the normal three-dit spacing.
    int latency = 3 * dit / 2;
    Tick(latency);
    assert(!KeyerDown());
    KeyerProtocolByte('E');
    Tick(2 * dit - latency - 1);
    assert(!KeyerDown());
    Tick();
    assert(KeyerDown() && !Echo('E'));
    Tick(dit);
    assert(!KeyerDown() && !Echo('E'));
    Tick(dit);
    assert(Echo('E'));
    Tick(3 * dit);
    assert(!KeyerPtt() && !KeyerDown());
    assert(!Echo('E'));
}

int main()
{
    KeyerInitialize();
    KeyerEventsEnable(true);
    KeyerProtocolByte(0);
    KeyerProtocolByte(2);
    uint8_t value;
    assert(KeyerEventRead(value) && value == 10);
    SetSpeed(30);
    KeyerSetMode(4);
    KeyerSetTiming(0, 0);
    KeyerSetWeight(50);
    KeyerSetRatio(50);
    KeyerSetCompensation(0);
    KeyerSetExtension(0);

    Late(160); // Default late echo: 40 ms after key-up, 80 ms to next mark.
    SetSpeed(99);
    Late(48);  // 12 ms after key-up, 24 ms to next mark.

    // Early echo remains selectable; it occurs at first key-down, after lead.
    SetSpeed(30);
    KeyerSetEcho(true);
    KeyerSetTiming(3, 0);
    KeyerProtocolByte('T');
    Tick();
    assert(KeyerPtt() && !KeyerDown() && !Echo('T'));
    Tick(119);
    assert(!KeyerDown() && !Echo('T'));
    Tick();
    assert(KeyerDown() && Echo('T'));
    Tick(960);
    assert(!KeyerDown() && !KeyerPtt() && !Echo('T'));

    puts("computer echo timing PASS (default late, 30/99 WPM, early with lead)");
}
