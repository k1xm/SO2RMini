// Copyright (c) 2026 Paul Young, K1XM
// SPDX-License-Identifier: BSD-3-Clause
// Replay observed WK3 and logger byte streams through the real parser and keyer.
#include "Keyer.h"
#include "KeyerProtocol.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <string>

static std::string echoes;
static unsigned passed;

static void Drain()
{
    uint8_t value;
    while (KeyerEventRead(value))
    {
        if (value >= 32 && value < 127)
        {
            echoes += static_cast<char>(value);
        }
    }
}

static void Send(std::initializer_list<uint8_t> bytes)
{
    for (uint8_t value : bytes)
    {
        KeyerProtocolByte(value);
        Drain();
    }
}

static void Text(const char* text)
{
    while (*text)
    {
        Send({static_cast<uint8_t>(*text++)});
    }
}

static void Wait(unsigned milliseconds)
{
    for (unsigned long tick = 0; tick < 4UL * milliseconds; ++tick)
    {
        KeyerTick(true);
        Drain();
    }
}

static void Reset(uint8_t speed = 20)
{
    Send({0,1,0,2,0x0a,0x0e,4,2,speed,4,0,0,9,6});
    KeyerEventsEnable(true);
    Send({0x16,0,0x16,2,0});
    echoes.clear();
}

static void Expect(const char* name, const char* expected)
{
    Wait(60000);
    if (echoes != expected || KeyerStatus() != 0xc0 || KeyerDown() || KeyerPtt())
    {
        std::fprintf(stderr, "%s FAIL: expected '%s', got '%s', status %02X, CW %u, PTT %u\n", name, expected, echoes.c_str(), KeyerStatus(), unsigned(KeyerDown()), unsigned(KeyerPtt()));
        std::exit(1);
    }
    ++passed;
    std::printf("%s PASS\n", name);
}

static void Edit(uint8_t position, uint8_t end)
{
    Send({0x16,1,position,'X',0x16,2,end});
}

static void N1mm(unsigned speeds, bool edit)
{
    Reset();
    // N1MM sets temporary speed 0x20, pads nine silent nulls, then queues exchange.
    for (unsigned i = 0; i < speeds; ++i)
    {
        Send({0x1c,0x20});
    }
    Text("W1ABC");
    Send({0x16,3,9});
    Text(" 5NN1");
    if (edit)
    {
        Wait(650);
        if (echoes != "W")
        {
            std::fprintf(stderr, "N1MM replay did not reach the intended edit window: '%s'\n", echoes.c_str());
            std::exit(1);
        }
        uint8_t position = 4 + speeds;
        uint8_t end = 19 + speeds;
        Send({0x16,1,position,0x16,3,1,0x16,2,end});
        Wait(265);
        if (echoes != "W")
        {
            std::fprintf(stderr, "N1MM replacement outside intended edit window\n");
            std::exit(1);
        }
        Send({0x16,1,position,'D',0x16,2,end});
    }
    Expect(!edit ? "NBE1 normal N1MM" : speeds == 1 ? "NBE6 N1MM live edit" : "NBE15 N1MM two speeds", edit ? "W1ABD 5NN1" : "W1ABC 5NN1");
}

static void WriteLog()
{
    Reset(15);
    Text("W1ABC");
    Wait(1007);
    Send({2,15}); Text(" 5NN 1");
    Expect("WLM-01", "W1ABC 5NN 1");

    Reset(15);
    Text("W1ABC");
    Wait(511); Send({2,15,8});
    Wait(376); Send({2,15,'D'});
    Wait(996); Send({2,15}); Text(" 5NN 1");
    Expect("WLM-02", "W1ABD 5NN 1");

    Reset(15);
    Text("W1ABC");
    Wait(919); Send({2,15,8});
    Wait(704); Send({2,15,8});
    Wait(168); Send({2,15,'X'});
    Wait(160); Send({2,15,'X'});
    Wait(1005); Send({2,15}); Text(" 5NN 1");
    Expect("WLM-03", "W1AXX 5NN 1");

    Reset(15);
    Text("W1ABC");
    Wait(559); Send({2,15,'D'});
    Wait(232); Send({2,15,'E'});
    Wait(440); Send({2,15,'F'});
    Wait(987); Send({2,15}); Text(" 5NN 1");
    Expect("WLM-04", "W1ABCDEF 5NN 1");

    Reset(15);
    Text("W1ABCDE");
    Wait(935); Send({2,15,8});
    Wait(128); Send({2,15,8});
    Wait(1004); Send({2,15}); Text(" 5NN 1");
    Expect("WLM-05", "W1ABC 5NN 1");
}

int main()
{
    KeyerInitialize();
    N1mm(1,false);
    N1mm(1,true);
    N1mm(2,true);

    Reset(); Send({6,1}); Text("ABCDEFG"); Edit(5,7); Send({6,0});
    Expect("NBE2 paused zero-based overwrite", "ABCDEXG");

    Reset(); Send({6,1,0x1c,0x20}); Text("ABCDEFG"); Edit(5,9); Send({6,0});
    Expect("NBE3 pending speed occupies two bytes", "ABCXEFG");

    Reset(); Send({6,1}); Text("ABCDE"); Send({0x16,2,0x14,'X',6,0});
    Expect("NBE4 append beyond end safely clamps", "ABCDEX");

    Reset(5); Send({0x1c,5}); Text("OABCDEFG"); Wait(1000); Edit(5,10);
    Expect("NBE5 consumed speed", "OABCXEFG");

    Reset(5); Text("OABCDEFG"); Wait(1000); Edit(5,8);
    Expect("NBE7 consumed ordinary character", "OABCDXFG");

    Reset(5); Send({0x1c,5,0x1c,5}); Text("OABCDEFG"); Wait(1000); Edit(5,12);
    Expect("NBE8 two consumed speeds", "OABXDEFG");

    Reset(5); Send({0x1a,1}); Text("OABCDEFG"); Wait(2000); Edit(5,10);
    Expect("NBE9 consumed timed wait", "OABCXEFG");

    Reset(5); Send({0x1b,'E','E'}); Text("OABCDEFG"); Wait(1500); Edit(5,11);
    Expect("NBE10 merge does not adjust origin", "EEOAXCDEFG");

    Reset(); Send({6,1}); Text("ABCDEFG"); Send({0x16,2,3,6,0});
    Expect("NBE11 reposition without truncation", "ABCDEFG");

    // Reuse physical ring slots, deliberately leaving nonzero old data.
    Reset(); Text("123456789"); Expect("NBE13 seed old data", "123456789");
    Reset(); Send({6,1}); Text("ABCDE"); Send({0x16,2,8,'X',0x16,1,8,'Y',0x16,2,9,6,0});
    Expect("NBE14 safe alternative to stale-data exposure", "ABCDEX");

    Reset(); Send({6,1}); Text("ABCDE"); Send({0x16,2,2,'X','Y',6,0});
    Expect("append-mode interior write preserves suffix", "ABXYE");

    Reset(5); Text("OABCDE"); Wait(1000); Send({0x16,2,0,'X',0x16,2,6,'Y'});
    Expect("committed append target rejected, valid selection recovers", "OABCDEY");

    Reset(); Send({6,1,0x1c,5,8,6,0}); Wait(10); Text("ABCDE"); Send({0x16,1,1,'X'});
    Expect("orphan speed does not adjust origin", "XBCDE");

    Reset(); Send({0x1c,5}); Wait(10); Text("ABCDE"); Send({0x16,1,2,'X'});
    Expect("speed executed before text retains effective origin", "AXCDE");

    // Cross both physical ring wrap and uint16_t wrap with an active origin.
    Reset();
    for (unsigned long i = 0; i < 65532UL; ++i)
    {
        Send({0x1f});
        KeyerTick(true);
    }
    Send({0x16,0,0x16,2,0,0x1c,5,0x1c,5});
    Text("OABCDEFG"); Wait(1000); Edit(5,12);
    Expect("two consumed speeds across uint16 wrap", "OABXDEFG");

    Reset(); Send({6,1});
    for (unsigned i = 0; i < 96; ++i)
    {
        Send({'E'});
    }
    assert(KeyerStatus() & 1);
    Send({0x16,2,2,'T'});
    assert(KeyerStatus() & 1); // no false XON on pointer reposition or interior write
    Send({0x16,2,255}); // clamp to end without writing or changing occupancy
    assert(KeyerStatus() & 1);
    for (unsigned i = 0; i < 65; ++i)
    {
        Send({8});
    }
    assert(!(KeyerStatus() & 1));
    Send({6,0});
    Expect("XOFF/XON tracks high-water occupancy", (std::string("EET") + std::string(28,'E')).c_str());

    Reset();
    for (unsigned i = 0; i < 400; ++i)
    {
        Send({0x1f});
        KeyerTick(true);
    }
    Send({6,1}); Text("ABCDE"); Send({0x16,2,255,'X',6,0});
    Expect("invalid origin cannot clamp into current message", "ABCDE");
    Send({0x16,0,6,1}); Text("ABCDE"); Send({0x16,1,2,'X',6,0});
    echoes.clear();
    Expect("origin reset recovers editing", "ABXDE");

    WriteLog();
    std::printf("logger/pointer regression %u/%u PASS\n", passed, passed);
}
