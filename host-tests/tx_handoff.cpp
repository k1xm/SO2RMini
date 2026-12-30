// Simulated hardware and UART: alternate CQ, destination and PTT ownership.
#include "Keyer.h"
#include "RadioControl.h"
#include "OTRSP.h"
#include <avr/io.h>
#include <cassert>
#include <cstdio>
#include <deque>
#include <string>
#include <vector>
#include <algorithm>

uint8_t PORTB, PORTD, DDRB, DDRD, PINB = 255;
static std::deque<uint8_t> input;
static std::vector<std::string> lines;

bool SerialRead(uint8_t& value)
{
    if (input.empty()) { return false; }
    value = input.front();
    input.pop_front();
    return true;
}

bool SerialFault() { return false; }

bool SerialOutputIdle() { return true; }
bool SerialWriteLine(const char* value)
{
    lines.emplace_back(value);
    return true;
}

static bool Cw1() { return PORTB & _BV(PB1); }
static bool Cw2() { return PORTB & _BV(PB2); }
static bool Ptt1() { return PORTD & _BV(PD2); }
static bool Ptt2() { return PORTD & _BV(PD3); }
static bool Tx2() { return PORTD & _BV(PD4); }

static void Service()
{
    for (int i = 0; i < 100; ++i) { OtrspService(); }
}

static void Command(const char* value)
{
    while (*value) { input.push_back(*value++); }
    input.push_back(13);
    Service();
}

static void Tick(int count = 1)
{
    while (count--)
    {
        RadioTick();
        KeyerManualService();
        Service();
        assert(!(Ptt1() && Ptt2()));
        assert(!(Cw1() && Cw2()));
        assert(!Cw1() || (!Ptt2() && !Tx2()));
        assert(!Cw2() || (!Ptt1() && Tx2()));
    }
}

static bool Seen(const char* value)
{
    return std::find(lines.begin(), lines.end(), value) != lines.end();
}

static bool OldPtt(bool from2) { return from2 ? Ptt2() : Ptt1(); }
static bool NewPtt(bool from2) { return from2 ? Ptt1() : Ptt2(); }
static bool NewCw(bool from2) { return from2 ? Cw1() : Cw2(); }

static void VerifySelection(bool from2)
{
    Command("?TX");
    assert(Seen(from2 ? "TX1" : "TX2"));
    assert(Seen(from2 ? "$TX1" : "$TX2"));
    assert(RadioGetTx() == (from2 ? 1 : 2));
    assert(Tx2() == from2);
}

static void StartNew(bool from2, int oldTail)
{
    // New radio cannot assert either output during the old tail or settling.
    for (int i = 0; i < oldTail; ++i)
    {
        Tick();
        assert(OldPtt(from2) && !NewPtt(from2) && !Cw1() && !Cw2());
        assert(Tx2() == from2);
    }
    Tick();
    assert(!Ptt1() && !Ptt2() && !Cw1() && !Cw2());
    assert(Tx2() != from2);
    Tick(79);
    assert(!Ptt1() && !Ptt2() && !Cw1() && !Cw2());
    Tick();
    assert(NewPtt(from2) && !OldPtt(from2) && !Cw1() && !Cw2());
    Tick(39);
    assert(!Cw1() && !Cw2());
    Tick();
    assert(NewCw(from2) && NewPtt(from2));
}

static void CompleteK(bool from2)
{
    Tick(479); assert(NewCw(from2));
    Tick(); assert(!NewCw(from2));
    Tick(159); assert(!NewCw(from2));
    Tick(); assert(NewCw(from2));
    Tick(159); assert(NewCw(from2));
    Tick(); assert(!NewCw(from2));
    Tick(160); assert(NewCw(from2));
    Tick(479); assert(NewCw(from2));
    Tick(); assert(!NewCw(from2));
    Tick(159); assert(!Seen("$KT4B"));
    Tick(); assert(Seen("$KT4B"));
    Tick(360); assert(!NewPtt(from2));
}

int main()
{
    KeyerInitialize();
    RadioInitialize();
    KeyerManualService();
    Tick(100);
    Command("EKT1");
    Command("ETX1");
    Command("KT0002");
    Command("VECHO0");
    Command("KT021E");
    Command("KT0E05");
    Command("KT0907");
    Command("KT040101");

    // Last T of a CQ at 30 WPM. New CQ arrives during its PTT tail.
    // Test both directions, with and without DXLog's usual clear command.
    for (int trial = 0; trial < 4; ++trial)
    {
        bool from2 = (trial & 1) == 0;
        Command(from2 ? "TX2" : "TX1");
        Tick(100);
        lines.clear();
        Command("KT54");
        Tick();
        assert(OldPtt(from2) && !Cw1() && !Cw2());
        Tick(40);
        assert(from2 ? Cw2() : Cw1());
        Tick(480);
        assert(!Cw1() && !Cw2() && OldPtt(from2));
        Tick(160);
        assert(Seen("$KT54"));
        if (trial < 2)
        {
            Command("KT1C1E");
            Command("RX1S");
            Command("KA");
            Command("KT0A");
            Command("KT15");
            Command("KT1C20");
            Command("KT0220");
            Command("RX2");
        }
        Tick(270); // 67.5 ms after late echo; 90 ticks of old tail remain.
        lines.clear();
        Command(from2 ? "TX1" : "TX2");
        VerifySelection(from2);
        Command("KT021E");
        Command(from2 ? "TX1" : "TX2"); // repeated selection is harmless
        Command("KT4B");
        assert(!Seen("$KTC2") && !Seen("$KT4B"));
        StartNew(from2, 90);
        CompleteK(from2);
        assert(!Seen("$KTC2"));
    }

    // Real interruption: abort an unfinished character, notify C2, accept
    // new CW immediately, send C0 after old tail, then send the new character.
    Command("TX1");
    Tick(100);
    Command("KT54");
    Tick(41);
    Tick(50);
    assert(Cw1());
    lines.clear();
    Command("TX2");
    VerifySelection(false);
    assert(Seen("$KTC2") && !Seen("$KTC0"));
    Command("KT4B");
    StartNew(false, 520);
    assert(Seen("$KTC0") && !Seen("$KT54"));
    CompleteK(false);

    // A second TX during drain discards the intermediate destination's queue.
    Command("KT54");
    Tick(41);
    Tick(50);
    assert(Cw2());
    lines.clear();
    Command("TX1");
    Command("KT4B");
    Tick(20);
    Command("TX2");
    Command("KT45");
    Tick(501);
    // Same physical destination: no new relay operation needed; honor lead.
    assert(!Cw1() && !Cw2());
    Tick(40);
    assert(Cw2());
    Tick(160);
    assert(!Cw2());
    Tick(520);
    assert(Seen("$KT45") && !Seen("$KT4B") && !Ptt2());

    // An explicit clear ordered after TX cancels the new work without
    // truncating the old radio's PTT tail.
    Command("KT54");
    Tick(41);
    Tick(50);
    lines.clear();
    Command("TX1");
    Command("KT4B");
    Command("KT0A");
    Tick(520);
    assert(Ptt2() && !Ptt1() && !Cw1() && !Cw2());
    Tick(2000);
    assert(!Ptt1() && !Ptt2() && !Cw1() && !Cw2() && !Seen("$KT4B"));

    // A held paddle across a clean handoff must not break into new CW.
    Command("KT54");
    Tick(41);
    Tick(480);
    Tick(160);
    Command("KT0A");
    Tick(270);
    PINB &= ~_BV(PB3);
    lines.clear();
    Command("TX2");
    Command("KT4B");
    StartNew(false, 90);
    CompleteK(false);
    Tick(1000);
    assert(!Cw2() && !Ptt2() && !Seen("$KTC2"));
    PINB = 255;
    Tick();
    PINB &= ~_BV(PB3);
    Tick(41);
    assert(Cw2());
    PINB = 255;
    Tick(3000);

    // An X1 after a TX request is for the new destination, not the old tail.
    Command("TX1");
    Tick(100);
    Command("KT54");
    Tick(41);
    Tick(480);
    Tick(160);
    Command("KT0A");
    Tick(270);
    Command("TX2");
    Command("X1");
    Tick(90);
    assert(Ptt1() && !Ptt2());
    Tick(80);
    assert(!Ptt1() && !Ptt2());
    Tick();
    assert(!Ptt1() && Ptt2() && !Cw1() && !Cw2());
    Command("X0");
    Tick();
    assert(!Ptt1() && !Ptt2());

    // A raw footswitch pulse during a tail invalidates the new queue even
    // when the pulse is too short to become a debounced PTT request.
    Command("KT54");
    Tick(41);
    Tick(480);
    Tick(160);
    Command("KT0A");
    Tick(270);
    lines.clear();
    Command("TX1");
    Command("KT4B");
    PINB &= ~_BV(PB0);
    Tick();
    PINB = 255;
    Tick(2000);
    assert(!Ptt1() && !Ptt2() && !Cw1() && !Cw2() && !Seen("$KT4B"));

    puts("TX handoff PASS (both directions, clear/natural tail, active abort, superseding TX, paddle/foot/host PTT)");
}
