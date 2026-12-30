// Host GPIO integration: real RadioTick, fake registers, no AVR timing claims.
#include "Keyer.h"
#include "ManualKeyer.h"
#include "RadioControl.h"
#include <avr/io.h>
#include <cassert>
#include <cstdio>
#include "OTRSP.h"
#include <deque>
#include <string>
#include <cstdlib>
uint8_t PORTB, PORTD, DDRB, DDRD, PINB = 255;
static std::deque<uint8_t> rx;
static std::string response;
bool SerialRead(uint8_t& v) { if (rx.empty()) { return false; } v=rx.front(); rx.pop_front(); return true; }
bool SerialFault() { return false; }
bool SerialOutputIdle() { return true; }
bool SerialWriteLine(const char* v) { response=v; return true; }
static std::string command(const char* text) {
    response.clear(); while (*text) { rx.push_back(*text++); } rx.push_back(13);
    for (int i=0;i<100;++i) { OtrspService(); }
    return response;
}
static bool cw() { return PORTB & (_BV(PB1)|_BV(PB2)); }
static bool ptt() { return PORTD & (_BV(PD2)|_BV(PD3)); }
static void tick(int n=1, uint8_t paddles=0) {
    PINB = 255 & ~(paddles & 1 ? _BV(PB3) : 0) & ~(paddles & 2 ? _BV(PB4) : 0);
    while (n--) { RadioTick(); KeyerManualService(); }
}
static void idle() { tick(10000); assert(!cw() && !ptt() && !KeyerPhysicalActive()); }
static bool cw1() { return PORTB & _BV(PB1); }
static bool cw2() { return PORTB & _BV(PB2); }
static bool ptt1() { return PORTD & _BV(PD2); }
static bool ptt2() { return PORTD & _BV(PD3); }
static void select(const char* tx) { command(tx); tick(100); }
int main()
{
    PINB = 255 & ~_BV(PB0);
    KeyerInitialize(); RadioInitialize(); KeyerManualService();
    command("KT54"); command("X1"); KeyerSetTune(true);
    for (int i=0;i<100;++i) { RadioTick(); assert(!cw() && !ptt()); }
    assert(RadioGetFoot());
    for (int i=0;i<3000;++i) { tick(); assert(!cw() && !ptt()); }
    PINB = 255 & ~_BV(PB0);
    for (int i=0;i<20;++i) { RadioTick(); }
    assert(ptt1()); tick(20); assert(!ptt());
    command("KT0002"); command("KT0907");
    KeyerSetSpeed(20); KeyerSetTiming(0,20); KeyerManualService();
    command("TX2"); command("KT54");
    tick(80); assert(!cw() && !ptt()); tick(); assert(cw2() && ptt2()); idle();
    select("TX1"); command("TX2"); command("X1"); command("KT54");
    tick(80); assert(!cw() && !ptt()); tick(); assert(cw2() && ptt2());
    tick(3000); assert(!cw() && ptt2()); command("X0"); tick(); assert(!ptt());
    select("TX1"); command("TX2"); command("X1"); command("X0"); tick(100); assert(!ptt());
    // Old queued work must never migrate, even without an intervening tick.
    select("TX1"); command("TX1"); command("KT41"); command("TX2"); for (int i=0;i<3000;++i) { tick(); assert(!cw() && !ptt()); } assert(!KeyerBusy());
    command("TX1"); command("KT41"); command("TX2"); command("KT54");
    tick(); assert(cw2() && !cw1()); for (int i=0;i<719;++i) { tick(); assert(cw2() && !cw1()); } tick(); assert(!cw()); idle();
    command("TX1"); tick(10); command("KT41"); command("TX2"); for (int i=0;i<3000;++i) { tick(); assert(!cw() && !ptt()); } assert(!KeyerBusy());
    // New host PTT and CW honor lead after settling.
    KeyerSetTiming(5,20); command("TX1"); command("X1"); command("KT54");
    tick(80); assert(!ptt() && !cw()); tick(); assert(ptt1() && !cw()); tick(199); assert(!cw()); tick(); assert(cw1());
    command("X0"); idle(); KeyerSetTiming(0,20);
    // Computer abort: old PTT remains for 380 ms, no CW on either radio.
    command("KT54"); tick(); assert(cw1() && ptt1()); command("TX2"); tick(); assert(!cw() && ptt1());
    tick(1519); assert(ptt1() && RadioGetTx()==2 && !(PORTD & _BV(PD4))); tick(); assert(!ptt() && RadioGetTx()==2); idle();
    // Manual abort: normal 480 ms hang after forced key-up.
    tick(1,1); assert(cw2() && ptt2()); command("TX1"); tick(1,1); assert(!cw() && ptt2());
    tick(1919,1); assert(ptt2()); tick(1,1); assert(!ptt() && RadioGetTx()==1); tick(100,1); assert(!cw()); idle();
    // Long tail does not reject new commands. A superseding TX discards them.
    KeyerSetTiming(0,255); command("KT54"); tick(); assert(cw1()); command("TX2"); tick(); tick(4100);
    assert(ptt1() && !cw()); assert(KeyerAppend('A')); KeyerSetTune(true); command("X1"); assert(RadioGetPtt());
    command("TX1"); tick(8000); assert(!cw() && !ptt() && RadioGetTx()==1 && !KeyerBusy());
    // Footswitch interlock and fresh press.
    PINB=255 & ~_BV(PB0); for(int i=0;i<20;++i) RadioTick(); assert(ptt1());
    command("TX2"); RadioTick(); assert(!ptt()); for(int i=0;i<100;++i) RadioTick(); assert(!ptt());
    tick(20); assert(!ptt()); PINB=255 & ~_BV(PB0); for(int i=0;i<20;++i) RadioTick(); assert(ptt2()); tick(20); assert(!ptt());
    // B4-DEF-01: no stale CW or tune after footswitch release.
    KeyerSetTiming(0,20);
    PINB=255 & ~_BV(PB0); for(int i=0;i<20;++i) RadioTick(); assert(ptt2());
    command("TX1"); for(int i=0;i<100;++i) RadioTick(); assert(!ptt());
    command("X1"); assert(!RadioGetPtt()); command("KT54");
    for(int i=0;i<100;++i) { RadioTick(); assert(!cw() && !ptt()); }
    for(int i=0;i<3000;++i) { tick(); assert(!cw() && !ptt()); }
    // Fresh commands work; tune and buffered PTT cannot survive interlock.
    command("KT54"); tick(); assert(cw1() && ptt1()); idle();
    PINB=255 & ~_BV(PB0); for(int i=0;i<20;++i) { RadioTick(); }
    command("TX2"); for(int i=0;i<100;++i) { RadioTick(); }
    command("KT0B01"); command("KT1801"); command("KT1901"); command("KT54");
    assert(!KeyerAppend('A')); command("KT0B00"); command("KT0214");
    for(int i=0;i<3000;++i) { tick(); assert(!cw() && !ptt()); }
    // Press after request but before relay operation: discard already accepted work.
    command("TX1"); command("KT54"); command("X1"); PINB=255 & ~_BV(PB0);
    for(int i=0;i<100;++i) { RadioTick(); assert(!cw() && !ptt()); }
    for(int i=0;i<3000;++i) { tick(); assert(!cw() && !ptt()); }
    // A fresh press after relay operation is allowed after settling.
    command("TX2"); tick(); PINB=255 & ~_BV(PB0);
    for(int i=0;i<79;++i) { RadioTick(); assert(!ptt()); }
    RadioTick(); assert(ptt2()); tick(20); assert(!ptt());
    // Release and reassert entirely during old-radio abort tail.
    select("TX1"); KeyerSetTiming(0,255); command("KT54"); tick(); assert(cw1() && ptt1());
    PINB=255 & ~_BV(PB0); for(int i=0;i<20;++i) { RadioTick(); }
    command("TX2"); RadioTick(); assert(!cw() && ptt1());
    PINB=255; for(int i=0;i<20;++i) { RadioTick(); assert(ptt1()); }
    assert(!RadioGetFoot() && KeyerAppend('A'));
    PINB=255 & ~_BV(PB0); for(int i=0;i<20;++i) { RadioTick(); assert(ptt1()); }
    for(int i=0;i<12000;++i) { RadioTick(); assert(!cw() && !ptt2()); }
    assert(RadioGetTx()==2 && RadioGetFoot() && !ptt());
    command("KT54"); assert(!KeyerAppend('A'));
    for(int i=0;i<3000;++i) { tick(); assert(!cw() && !ptt()); }
    KeyerSetTiming(0,20);
    // Manual gap abort subtracts the already elapsed gap.
    tick(1,1); assert(cw2()); tick(240); assert(!cw() && ptt2()); tick(100);
    command("TX1"); tick(); assert(ptt2()); tick(1819); assert(ptt2()); tick(); assert(!ptt() && RadioGetTx()==1); idle();
    // No automatic PTT: do not wait for a latch-only tail.
    KeyerSetAutoPtt(false); command("KT54"); tick(); assert(cw1() && !ptt()); command("TX2"); tick(); assert(!cw() && !ptt() && RadioGetTx()==2); idle(); KeyerSetAutoPtt(true);
    // Old host PTT is canceled; an X1 ordered after TX belongs to new radio.
    command("X1"); tick(); assert(ptt2()); command("TX1"); command("X1"); assert(RadioGetPtt()); tick(80); assert(!ptt()); tick(); assert(ptt1() && !ptt2()); command("X0"); tick(); assert(!ptt());
    // VLATCH follows the old computer session through the abort tail.
    KeyerSetTiming(0,20); command("RX1"); command("VLATCH1"); command("KT54"); tick(); assert(cw1() && (PORTD & _BV(PD7)));
    command("TX2"); tick(); assert(!cw() && ptt1() && (PORTD & _BV(PD7))); tick(1520); assert(!ptt() && !(PORTD & _BV(PD7))); idle();
    puts("TX sequencing and abort GPIO integration PASS");
}
