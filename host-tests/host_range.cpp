#include "BuildConfig.h"
#include "Configuration.h"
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
    Command(5, minimum);
    KeyerProtocolByte(span);
    KeyerProtocolByte(255);
}

static void Defaults(uint8_t speed, uint8_t minimum, uint8_t span)
{
    const uint8_t parameters[] = {4,speed,0,50,0,0,minimum,span,0,0,0,50,50,1,0};
    KeyerProtocolByte(15);
    for (uint8_t value : parameters) { KeyerProtocolByte(value); }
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

static void Speed(uint8_t expected, char expectedSource)
{
    char source;
    assert(KeyerNormalSpeed(source) == expected && source == expectedSource);
}

static void Dit(int ticks)
{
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

static void Edit(uint8_t field, uint8_t value)
{
    Configuration c = ConfigurationGet();
    c.keyer[field] = value;
    ConfigurationSet(c);
    KeyerOperatorEdit(field, value);
}

static void Pot(uint16_t value)
{
#if ENABLE_SPEED_POT
    for (int i = 0; i < 60; ++i) { KeyerPotSample(value); }
#else
    (void)value;
#endif
}

static void Test(uint8_t wkcfg)
{
    Configuration c = ConfigurationDefaults();
    c.wkcfg = wkcfg;
    c.keyer[0] = 30;
    c.keyer[9] = 0; // This suite isolates speed and assumes immediate key-down.
    ConfigurationSet(c);
    KeyerOperatorApply();
    ConfigurationSave();
    Pot(0);
    Command(0, 2);
    Expect(10);

    Range(10, 30); // 10..40, regardless of VWKCFG.
    Command(2, 40);
    Speed(40, 'L');
    Dit(120);
    Command(2, 41);
    Command(2, 5);
    Speed(40, 'L');
    Dit(120);
    Command(3, 60);
    Dit(wkcfg ? 144 : 120); // Timing protection still applies.
    Command(3, 50);
    Command(2, 20);
    Range(25, 15);
    Speed(25, 'L');
    Dit(192);
    Command(2, 40);
    Range(10, 15);
    Speed(25, 'L');
    Dit(192);
    Range(10, 30);
    Command(2, 0);
    Speed(10, ENABLE_SPEED_POT ? 'P' : 'L');
    Dit(480);
    KeyerProtocolByte(7);
    Expect(0x80);
    Pot(1023);
#if ENABLE_SPEED_POT
    uint8_t value;
    assert(KeyerPotReport(value) && value == 0x9e);
#endif
    KeyerProtocolByte(7);
    Expect(ENABLE_SPEED_POT ? 0x9e : 0x80);
    Speed(ENABLE_SPEED_POT ? 40 : 10, ENABLE_SPEED_POT ? 'P' : 'L');
    Dit(ENABLE_SPEED_POT ? 120 : 480);

    Defaults(25, 10, 20); // Load Defaults must honor range too.
    Speed(25, 'L');
    Dit(192);
    Command(2, 31);
    Speed(25, 'L');
    Command(2, 30);
    Speed(30, 'L');
    Dit(160);
    assert(ConfigurationGet().keyer[12] == 5);
    assert(ConfigurationGet().keyer[13] == 94);

    // Operator edits change RAM, not the range negotiated by the open host.
    Edit(12, 20);
    Edit(13, 60);
    Command(2, 10);
    Speed(10, 'L');
    Dit(480);
    Command(2, 31);
    Speed(10, 'L');
    KeyerOperatorApply(); // Same rule on an explicit restore of settings.
    Speed(30, 'L');
    Command(2, 50);
    Speed(30, 'L');
    Command(2, 0);
    KeyerProtocolByte(7);
    Expect(ENABLE_SPEED_POT ? 0x94 : 0x80);
    Speed(ENABLE_SPEED_POT ? 30 : 10, ENABLE_SPEED_POT ? 'P' : 'L');
    Command(0, 3);
    Drain();
    Speed(ENABLE_SPEED_POT ? 80 : 30, ENABLE_SPEED_POT ? 'P' : 'M');
    Dit(ENABLE_SPEED_POT ? 60 : 160);
    assert(ConfigurationStored().keyer[12] == 5);
    assert(ConfigurationStored().keyer[13] == 94);

    // Reopening adopts the operator range until the new host supplies its own.
    Command(0, 2);
    Expect(10);
    Command(2, 80);
    Speed(80, 'L');
    Dit(60);
    Command(0, 3);
    Drain();
}

int main()
{
    KeyerInitialize();
    KeyerEventsEnable(true);
    Test(0);
    Test(1);
    printf("host speed range PASS (pot=%d, VWKCFG0 and VWKCFG1)\n", ENABLE_SPEED_POT);
}
