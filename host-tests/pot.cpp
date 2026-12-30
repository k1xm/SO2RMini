#include "Keyer.h"
#include "KeyerProtocol.h"
#include <cassert>
#include <cstdio>

static void Command(uint8_t command, uint8_t parameter)
{
    KeyerProtocolByte(command);
    KeyerProtocolByte(parameter);
}

static void Range(uint8_t minimum, uint8_t span)
{
    KeyerProtocolByte(5);
    KeyerProtocolByte(minimum);
    KeyerProtocolByte(span);
    KeyerProtocolByte(255);
}

static void Expect(uint8_t expected)
{
    uint8_t value;
    assert(KeyerEventRead(value) && value == expected);
}

static void Drain()
{
    uint8_t value;
    while (KeyerEventRead(value)) {}
}

static void MovePot(uint16_t adc)
{
    for (int i = 0; i < 60; ++i) { KeyerPotSample(adc); }
}

static void Dit(int ticks)
{
    // Direct append also lets us measure the standalone speed after host close.
    assert(KeyerAppend('E'));
    KeyerTick(true);
    assert(KeyerDown());
    for (int i = 1; i < ticks; ++i)
    {
        KeyerTick(true);
        assert(KeyerDown());
    }
    KeyerTick(true);
    assert(!KeyerDown());
    for (int i = 0; i < 4000; ++i) { KeyerTick(true); }
    Drain();
}

int main()
{
    KeyerInitialize();
    KeyerEventsEnable(true);

    // Default 5..99 standalone range. Host starting with the pot at maximum
    // must never receive DE (a WinKey status byte) instead of a pot report.
    KeyerPotSample(1023);
    uint8_t value;
    KeyerProtocolByte(7);
    assert(!KeyerEventRead(value));
    Command(0, 2);
    Expect(10);
    KeyerProtocolByte(7);
    Expect(0xbf);

    MovePot(0);
    assert(KeyerPotReport(value) && value == 0x80);
    MovePot(1023);
    assert(KeyerPotReport(value) && value == 0xbf);
    assert(!KeyerPotReport(value));
    KeyerProtocolByte(7);
    Expect(0xbf);

    Command(2, 0); // Host selects pot: actual speed = minimum + reported offset.
    Dit(71);       // 68 WPM.
    Command(2, 99);
    Dit(48);       // Fixed host speed still reaches 99 WPM.

    // Exactly 63 WPM span and ordinary 30 WPM span retain the true endpoint.
    Range(10, 63);
    KeyerProtocolByte(7);
    Expect(0xbf);
    Range(10, 30);
    MovePot(0);
    KeyerProtocolByte(7);
    Expect(0x80);
    MovePot(1023);
    assert(KeyerPotReport(value) && value == 0x9e);
    assert(!KeyerPotReport(value));
    KeyerProtocolByte(7);
    Expect(0x9e);
    Command(2, 0);
    Dit(120); // 40 WPM.

    // Host close restores the full configured standalone pot range.
    Command(0, 3);
    assert(!KeyerPotReport(value));
    KeyerProtocolByte(7);
    assert(!KeyerEventRead(value));
    Dit(48); // Default 99 WPM at top of travel.
    Command(0, 2);
    Expect(10);
    KeyerProtocolByte(7);
    Expect(0xbf);

    Command(0, 1); // Admin reset closes host too.
    Drain();
    KeyerProtocolByte(7);
    assert(!KeyerEventRead(value));
    Command(0, 2);
    Expect(10);
    KeyerProtocolByte(7);
    Expect(0xbf);

    puts("pot checks passed (six-bit reports, host pot/fixed speed, standalone range)");
}
