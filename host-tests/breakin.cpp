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
static void start(uint8_t mode) {
    KeyerSetBreakMode(mode); KeyerSetSpeed(20); KeyerSetTiming(0,20); KeyerManualService();
    assert(KeyerAppend('T')); assert(KeyerAppend('T')); tick(); assert(cw() && ptt());
}
int main() {
    KeyerInitialize(); RadioInitialize(); KeyerManualService(); tick(100);
    assert(command("?VBREAK")=="VBREAK0"); command("VBREAK1"); assert(command("?VBREAK")=="VBREAK1");
    command("VBREAK2"); assert(command("?VBREAK")=="VBREAK1");
    command("VRESET"); assert(command("?VBREAK")=="VBREAK0");
    // Compatibility: ordinary dah completes, brief touch discarded.
    start(0); tick(99); tick(1,1); assert(cw() && KeyerPhysicalActive());
    tick(79,1); tick(540); assert(cw()); tick(); assert(!cw());
    assert(!KeyerAppend('E')); idle();
    // Takeover: original dah 720 ticks, gap 240, remembered dit 240.
    start(1); tick(99); tick(80,1); tick(540); assert(cw()); tick(); assert(!cw() && ptt());
    tick(239); assert(!cw() && ptt()); tick(); assert(cw() && ptt());
    tick(239); assert(cw() && ptt()); tick(); assert(!cw() && ptt()); idle();
    // Compatibility held paddle: no CW until release/repress.
    start(0); tick(2000,1); assert(!cw() && KeyerPhysicalActive()); tick(); tick(1,1); assert(cw()); idle();
    // Tune abort immediate; takeover request preserved.
    KeyerSetBreakMode(1); KeyerSetTune(true); tick(); assert(cw()); tick(1,2); assert(!cw()); tick(239); assert(!cw() && ptt()); tick(); assert(cw()); tick(719); assert(cw()); tick(); assert(!cw()); idle();
    // Timed carrier takeover: buffered speed must not determine manual gap.
    assert(KeyerAppendCommand(0x1c,40,true)); assert(KeyerAppendCommand(0x19,5,true)); assert(KeyerAppend('T')); tick(2); assert(cw());
    tick(1,1); assert(!cw() && ptt()); tick(239); assert(!cw() && ptt()); tick(); assert(cw() && ptt()); tick(239); assert(cw()); tick(); assert(!cw()); idle();
    // Timed carrier abort, wait and pause cancel.
    KeyerSetBreakMode(0); assert(KeyerAppendCommand(0x19,2,true)); tick(); assert(cw()); tick(1,1); assert(!cw()); idle();
    assert(KeyerAppendCommand(0x1a,2,true)); tick(); assert(KeyerStatus() & 0x10); tick(1,1); assert(!(KeyerStatus() & 0x10)); idle();
    KeyerSetPause(true); assert(KeyerAppend('T')); tick(1,1); assert(!(KeyerStatus() & 0x10)); idle();
    // Buffered speed canceled, manual dit at normal speed.
    KeyerSetBreakMode(1); assert(KeyerAppendCommand(0x1c,40,true)); assert(KeyerAppend('T')); tick(); assert(cw());
    tick(1,1); tick(359); assert(!cw()); tick(119); assert(!cw()); tick(); assert(cw()); tick(239); assert(cw()); tick(); assert(!cw()); idle();
    // Takeover during PTT lead preserves remaining lead and suppresses computer CW.
    KeyerSetTiming(10,20); KeyerSetBreakMode(1); assert(KeyerAppend('T')); tick(); assert(ptt() && !cw());
    tick(99); tick(1,1); tick(299); assert(!cw() && ptt()); tick(); assert(cw() && ptt());
    tick(239); assert(cw()); tick(); assert(!cw()); idle();
    // Takeover during element gap: no further computer elements.
    KeyerSetTiming(0,20); assert(KeyerAppend('A')); tick(); tick(240); assert(!cw());
    tick(99); tick(1,2); tick(139); assert(!cw()); tick(); assert(cw()); tick(719); assert(cw()); tick(); assert(!cw()); idle();
    // TX change during pending takeover must discard remembered request.
    start(1); tick(1,1); RadioSetTx(2); idle(); assert(RadioGetTx()==2);
    // VLATCH GPIO ownership: TX2, requested RX2, latched RX1.
    command("RX2"); command("VLATCH1");
    auto rx2 = []() { return (PORTD & (_BV(PD5)|_BV(PD7))) == _BV(PD7); };
    tick(); assert(rx2());
    start(0); assert(!rx2()); tick(1,1); tick(719); assert(!cw() && !rx2());
    tick(1519); assert(ptt() && !rx2()); tick(); assert(!ptt() && rx2()); idle();
    start(1); assert(!rx2()); tick(1,1); tick(719); assert(!cw() && !rx2());
    tick(239); assert(!rx2()); tick(); assert(cw() && ptt() && rx2());
    tick(239); assert(rx2()); tick(); assert(!cw() && ptt() && rx2()); idle();
    // Lead ownership transfers immediately, but PTT stays asserted.
    KeyerSetTiming(10,20); assert(KeyerAppend('T')); tick(); assert(ptt() && !cw() && !rx2());
    tick(99); tick(1,1); assert(ptt() && !cw() && rx2()); tick(299); assert(!cw()); tick(); assert(cw() && rx2()); idle();
    KeyerSetTiming(0,20);
    // Independent host PTT retains VLATCH through manual takeover.
    command("X1"); start(1); tick(1,1); tick(959); assert(cw() && !rx2());
    command("X0"); tick(); assert(cw() && ptt() && rx2()); idle();
    // Tune never activates VLATCH, timed carrier does until manual takeover.
    KeyerSetTune(true); tick(); assert(cw() && rx2()); tick(1,1); tick(240); assert(cw() && rx2()); idle();
    assert(KeyerAppendCommand(0x19,5,true)); tick(); assert(cw() && !rx2()); tick(1,1); tick(240); assert(cw() && rx2()); idle();
    assert(command("?RX")=="RX2"); command("VLATCH0");
    // REF-PTT-01: interrupted ordinary tail uses restored normal speed.
    KeyerSetBreakMode(0);
    for (uint8_t normal : {20, 10})
    {
        uint8_t overrideSpeed = normal == 20 ? 10 : 20;
        int element = overrideSpeed == 10 ? 1440 : 720;
        int post = (normal == 20 ? 720 : 1440) + 800;
        KeyerSetSpeed(normal); KeyerSetTiming(0,20);
        assert(KeyerAppendCommand(0x1c,overrideSpeed,true));
        assert(KeyerAppend('T')); assert(KeyerAppend('T')); tick();
        tick(1,1); tick(element-2); assert(cw()); tick(); assert(!cw());
        tick(post-1); assert(ptt()); tick(); assert(!ptt()); idle();
    }
    // Physical interruption in each ordinary spacing phase, reciprocal speeds.
    for (uint8_t normal : {20, 10})
    {
        uint8_t overrideSpeed = normal == 20 ? 10 : 20;
        int d = overrideSpeed == 10 ? 480 : 240;
        int post = (normal == 20 ? 720 : 1440) + 800;
        for (int phaseIndex=0; phaseIndex<3; ++phaseIndex)
        {
            KeyerSetSpeed(normal); KeyerSetTiming(0,20);
            assert(KeyerAppendCommand(0x1c,overrideSpeed,true));
            assert(KeyerAppend(phaseIndex==0 ? 'A' : 'T'));
            assert(KeyerAppend('T')); tick();
            tick(phaseIndex==0 ? d : 3*d); assert(!cw() && ptt());
            int elapsed = phaseIndex==2 ? d+20 : 20;
            tick(elapsed); assert(!cw() && ptt());
            tick(1,1); assert(!cw() && ptt());
            tick(post-elapsed-2); assert(!cw() && ptt());
            tick(); assert(!cw() && !ptt()); idle();
        }
    }
    // Tune off, clear, and timed abort share the two-dit carrier tail.
    KeyerSetSpeed(20);
    for (uint8_t programmedTail : {20, 0})
    {
        KeyerSetTiming(0,programmedTail);
        for (int operation=0; operation<3; ++operation)
        {
            if (operation==2) { assert(KeyerAppendCommand(0x19,5,true)); }
            else { KeyerSetTune(true); }
            tick(); assert(cw() && ptt());
            if (operation==0) { KeyerSetTune(false); }
            else if (operation==1) { KeyerAbort(); }
            else { tick(1,1); }
            int post=480+40*programmedTail-(operation==2 ? 1 : 0);
            tick(post-1); assert(!cw() && ptt()); tick(); assert(!ptt()); idle();
        }
    }
    // Normal completion retains buffered speed across idle.
    KeyerSetTiming(0,20); KeyerSetSpeed(20);
    assert(KeyerAppendCommand(0x1c,10,true)); assert(KeyerAppend('T'));
    tick(); tick(1439); assert(cw()); tick(); assert(!cw());
    tick(2239); assert(ptt()); tick(); assert(!ptt()); idle();
    assert(KeyerAppend('T')); tick(); tick(1439); assert(cw()); tick(); assert(!cw()); idle();
    // Event reporting: early computer echo, paddle-touched, manual echo, idle.
    KeyerEventsEnable(true); KeyerSetManualEchoHost(true); KeyerSetMode(0x44);
    start(1); tick(100,1); tick(5000);
    uint8_t v; bool touched=false, manualE=false, space=false, idleSeen=false;
    while (KeyerEventRead(v)) {
        if (v==0xc2) { touched=true; }
        if (v=='E') { assert(touched); manualE=true; }
        if (v==' ') { assert(manualE); space=true; }
        if (v==0xc0) { assert(space); idleSeen=true; }
    }
    assert(touched && manualE && space && idleSeen);
    puts("physical break-in GPIO integration PASS");
}
