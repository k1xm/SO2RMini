// Physical WK3 PB1-PB8 reference behavior, exercised through real RadioTick
// and WinKey parser with simulated GPIO. No AVR timing claim.
#include "Keyer.h"
#include "KeyerProtocol.h"
#include "ManualKeyer.h"
#include "RadioControl.h"
#include <avr/io.h>
#include <cassert>
#include <cstdio>
#include <initializer_list>
#include <vector>

uint8_t PORTB, PORTD, DDRB, DDRD, PINB = 255;

static void send(std::initializer_list<uint8_t> bytes)
{
    for (uint8_t b : bytes) { KeyerProtocolByte(b); }
}

static std::vector<uint8_t> events()
{
    std::vector<uint8_t> result;
    uint8_t b;
    while (KeyerEventRead(b)) { result.push_back(b); }
    return result;
}

static void expect(std::initializer_list<uint8_t> bytes)
{
    assert(events() == std::vector<uint8_t>(bytes));
}

static bool cw() { return PORTB & (_BV(PB1) | _BV(PB2)); }
static bool ptt() { return PORTD & (_BV(PD2) | _BV(PD3)); }

static void tick(unsigned n = 1, uint8_t paddles = 0)
{
    PINB = 255 & ~(paddles & 1 ? _BV(PB3) : 0) & ~(paddles & 2 ? _BV(PB4) : 0);
    while (n--)
    {
        RadioTick();
        KeyerManualService();
    }
}

static void reject()
{
    send({'T', 'E', 'S', 'T'});
    send({0x18, 1, 0x19, 1, 0x1a, 1, 0x1b, 0x1c, 10, 0x1e, 0x1f});
    send({0x16, 3, 4}); // Insert nulls, also subject to the admission gate.
    send({0x0b, 1}); // Immediate tune must not take over manual CW.
    expect({});
}

static void normalMessage(unsigned dit)
{
    send({'E'});
    tick();
    assert(cw());
    expect({0xc4});
    tick(dit);
    assert(!cw());
    tick(3 * dit + 5);
    expect({'E', 0xc0});
    assert(!cw() && !ptt());
}

int main()
{
    KeyerInitialize();
    RadioInitialize();
    KeyerManualService();
    tick(100);
    KeyerEventsEnable(true);
    // Standalone keying generates no host status.
    tick(1, 1);
    assert(cw());
    tick(3000);
    expect({});
    send({0, 2});
    expect({10});
    send({2, 5, 0x0e, 4, 4, 0, 0});
    KeyerManualService();
    const unsigned dit = 960;
    const unsigned multipliers[] = {8, 9, 11, 15};

    // Exercise every hang setting, both physical PTT states, both paddles,
    // and each VBREAK mode. Reject while held, final element, and hang;
    // clear either during an element or during hang (or not at all).
    for (unsigned autoPtt = 0; autoPtt <= 1; ++autoPtt)
    {
        for (unsigned selection = 0; selection < 4; ++selection)
        {
            for (uint8_t paddle : {1, 2})
            {
                for (unsigned clearPhase = 0; clearPhase < 3; ++clearPhase)
                {
                    KeyerSetBreakMode(clearPhase & 1);
                    send({9, static_cast<uint8_t>(6 | autoPtt | (selection << 4))});
                    unsigned length = paddle == 1 ? dit : 3 * dit;
                    unsigned hang = multipliers[selection] * dit;
                    tick(1, paddle);
                    assert(cw() && ptt() == bool(autoPtt) && ManualActive());
                    expect({0xc6});
                    send({0x15});
                    expect({0xc6});
                    reject(); // Paddle still held.
                    tick(1); // Release, committed element still active.
                    assert(cw());
                    reject();
                    if (clearPhase == 1)
                    {
                        send({0x0a});
                        expect({0xc2});
                        assert(cw());
                        reject();
                    }
                    tick(length - 2);
                    assert(cw());
                    tick();
                    assert(!cw() && ptt() == bool(autoPtt) && ManualActive());
                    tick(hang / 2);
                    assert(!cw() && ptt() == bool(autoPtt) && ManualActive());
                    reject();
                    if (clearPhase == 2)
                    {
                        send({0x0a});
                        expect({0xc2});
                        reject();
                    }
                    send({0x15});
                    expect({static_cast<uint8_t>(clearPhase ? 0xc2 : 0xc6)});
                    tick(hang - hang / 2 - 1);
                    assert(ManualActive() && !cw());
                    reject(); // Last tick before expiry, still no admission.
                    tick();
                    assert(!ManualActive() && !cw() && !ptt());
                    if (clearPhase) { expect({0xc0}); }
                    else { expect({0xc4, 0xc0}); }
                    tick(10);
                    expect({});
                    assert(!cw());
                    normalMessage(dit);
                }
            }
        }
    }

    // Repeated dits while held, not just one tap. Clear does not reassert BUSY.
    send({9, 7});
    tick(1, 1);
    expect({0xc6});
    tick(2 * dit, 1);
    assert(cw());
    send({0x0a});
    expect({0xc2});
    tick(2 * dit, 1);
    assert(cw() && KeyerStatus() == 0xc2);
    reject();
    tick(9 * dit);
    expect({0xc0});
    assert(!cw() && !ptt());
    normalMessage(dit);

    // Events disabled does not disable lockout or alter manual timing.
    KeyerEventsEnable(false);
    tick(1, 2);
    assert(KeyerStatus() == 0xc6);
    reject();
    tick(11 * dit);
    assert(KeyerStatus() == 0xc0);
    KeyerEventsEnable(true);
    expect({});
    normalMessage(dit);

    // Existing computer-to-manual takeover: clear must not drop physical
    // lockout or truncate the committed computer element.
    KeyerSetBreakMode(1);
    send({'T', 'T'});
    tick();
    expect({0xc4});
    tick(1, 1);
    expect({0xc2});
    assert(cw() && KeyerPhysicalActive());
    send({0x0a});
    expect({});
    assert(cw() && KeyerPhysicalActive());
    reject();
    tick(20 * dit);
    assert(!cw() && !ptt() && !KeyerPhysicalActive());
    expect({0xc0});
    normalMessage(dit);

    // Host close during manual CW removes host status without interrupting
    // the existing manual element; subsequent standalone taps remain silent.
    tick(1, 1);
    expect({0xc6});
    send({0, 3});
    expect({0xc0});
    assert(cw());
    tick(15 * dit);
    expect({});
    tick(1, 1);
    tick(15 * dit);
    expect({});
    // Open a host during standalone manual CW and immediately submit data
    // before another timer tick. Revision must precede C6; no data queued.
    tick(1, 1);
    send({0, 2, 'T', 'E'});
    expect({10, 0xc6});
    tick(15000);
    expect({0xc4, 0xc0});
    normalMessage(240); // Host reopened at operator default 20 WPM.
    puts("manual host break-in PB1-PB8 PASS (48 combinations, held dit, event gating, takeover clear, host close)");
}
