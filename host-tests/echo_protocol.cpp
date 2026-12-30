#include "Keyer.h"
#include "KeyerProtocol.h"
#include <cassert>
#include <cstdio>

static void cmd(uint8_t a, uint8_t b)
{
    KeyerProtocolByte(a);
    KeyerProtocolByte(b);
}

static void tick(unsigned n, uint8_t p = 0)
{
    while (n--)
    {
        KeyerManualTick(p, true);
        KeyerManualService();
    }
}

static void empty()
{
    uint8_t v;
    assert(!KeyerEventRead(v));
}

static void expect(uint8_t c)
{
    uint8_t v;
    assert(KeyerEventRead(v) && v == c);
}

int main()
{
    KeyerInitialize();
    KeyerEventsEnable(true);
    cmd(14, 0x40);
    KeyerManualService();
    tick(1, 1);
    tick(3000);
    empty(); // Standalone paddle echo and status suppressed.
    cmd(0, 2);
    expect(10);
    tick(1, 1);
    expect(0xc6);
    tick(720);
    expect('E');
    tick(1200);
    expect(' ');
    tick(1000);
    expect(0xc4);
    expect(0xc0);
    empty();
    KeyerEventsEnable(false);
    tick(1, 1);
    tick(3000);
    KeyerEventsEnable(true);
    empty();
    cmd(14, 4);
    tick(1, 1);
    tick(3000);
    expect(0xc6);
    expect(0xc4);
    expect(0xc0);
    empty();
    cmd(14, 0x40);
    tick(1, 1);
    expect(0xc6);
    tick(240);
    cmd(0, 3);
    expect(0xc0);
    tick(3000);
    empty();
    puts("echo protocol PASS");
}
