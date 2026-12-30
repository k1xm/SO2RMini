// Copyright (c) 2026 Paul Young, K1XM
// SPDX-License-Identifier: BSD-3-Clause
#include "Keyer.h"
#include "KeyerProtocol.h"
#include <cassert>
#include <cstdio>
#include <string>
#include <initializer_list>

static void Send(std::initializer_list<uint8_t> bytes)
{
    for (uint8_t value : bytes)
    {
        KeyerProtocolByte(value);
    }
}
static void Tick(unsigned n)
{
    while (n--)
    {
        KeyerTick(true);
    }
}
static void Reset()
{
    Send({0,1,0,2,2,99,4,0,0,9,6});
    KeyerEventsEnable(true);
}
static std::string Echo(unsigned n = 20000)
{
    std::string result;
    while (n--)
    {
        KeyerTick(true);
        uint8_t value;
        while (KeyerEventRead(value))
        {
            if (value >= 32 && value < 127)
            {
                result += static_cast<char>(value);
            }
        }
    }
    return result;
}
int main()
{
    KeyerInitialize();
    Reset();
    Send({'O','A','B','C',8,'E'});
    assert(Echo() == "OABE");
    Reset();
    Send({'O','A','B','C',22,1,2,'E'});
    assert(Echo() == "OAEC");
    Reset();
    Send({'O','A','B','C',22,2,2,'E'});
    assert(Echo() == "OAEC"); // reposition and write, preserving suffix
    Reset();
    Send({'O','A','B','C',22,1,1,22,3,2});
    assert(Echo() == "OC");
    Reset();
    Send({'E','T',22,1,0});
    Tick(1);
    Send({'A'}); // already committed E cannot be edited
    assert(Echo() == "ET");
    Send({'A'});
    assert(Echo() == "A");
    Reset();
    Send({'E',25,1,8,'T'});
    assert(Echo(400000) == "E"); // T becomes timed-keydown parameter
    Reset();
    Send({'E',25,1,'T',22,1,1,'A'});
    assert(Echo() == "EAT");
    Reset();
    Send({'E',28,1,'T',22,1,2,'A'});
    assert(Echo() == "ET"); // A is now speed parameter
    Reset();
    Send({6,1});
    for (int i = 0; i < 96; ++i) { Send({'E'}); }
    assert(KeyerStatus() & 1);
    for (int i = 0; i < 65; ++i) { Send({8}); }
    assert(!(KeyerStatus() & 1));
    Send({6,0});
    assert(Echo() == std::string(31,'E'));
    Reset();
    Send({24,1}); Tick(1); assert(KeyerPtt());
    Send({6,1});
    for (int i = 0; i < 128; ++i) { Send({'E'}); }
    Send({'T'}); // overflow, clear and discard T
    assert(!KeyerPtt() && KeyerStatus() == 0xc0);
    Send({'A'}); assert(Echo() == "A");
    Reset();
    Send({6,1});
    for (int i = 0; i < 127; ++i) { Send({'E'}); }
    Send({25,1}); // parameter overflows and clears
    assert(KeyerStatus() == 0xc0);
    Send({'T'}); assert(Echo() == "T");
    Reset();
    // Move through physical ring wrap and uint16_t counter wrap.
    for (unsigned i = 0; i < 66000; ++i)
    {
        Send({31}); Tick(1);
    }
    Send({22,0,'E','T',22,1,1,'A'});
    assert(Echo() == "EA");
    Reset();
    Send({6,1,22,3,129}); // null overflow clears and stops this command
    assert(KeyerStatus() == 0xc0);
    Send({'E'}); assert(Echo() == "E");
    Reset();
    Send({28,5,8}); // orphan speed command
    Tick(10);
    Send({'E'}); assert(Echo() == "E");
    Reset();
    Send({25,1,8}); // orphan timed command
    Tick(10); assert(!KeyerDown());
    Send({'E'}); assert(Echo() == "E");
    Reset();
    Send({25,1,25,1,8}); // orphan adjacent timed command
    Tick(5000); assert(!KeyerDown());
    Send({'E'}); assert(Echo() == "E");
    Reset();
    Send({27,'A',8,'E','R'}); assert(Echo() == "ER");
    Reset();
    Send({6,1});
    for (int i = 0; i < 128; ++i) { Send({'E'}); }
    Send({28,65}); // command overflows; subsequent raw parameter is A
    assert(Echo() == "A");
    puts("dev3a editing checks passed");
}
