#include "ManualKeyer.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>
static void tick(unsigned n, uint8_t p=0, uint8_t mode=4, uint8_t lead=0, uint8_t pin=7)
{
    while(n--) { ManualTick(p,true,mode,true,lead,pin); }
}
static void reset(uint8_t profile=0, uint8_t sw=50)
{
    ManualStop(); tick(1);
    auto p=PaddleDefaults(); p.profile=profile;
    auto t=PaddleCalculate(p,sw,20,240,240,720,240,240);
    ManualPublish({240,720,240,0,240,t,t});
}
int main()
{
    reset(); tick(1,1,4,10); assert(ManualPtt() && !ManualDown());
    tick(399); assert(!ManualDown()); tick(1); assert(ManualDown());
    tick(239); assert(ManualDown()); tick(1); assert(!ManualDown());
    tick(1919); assert(ManualPtt()); tick(1); assert(!ManualActive());
    // Opposite memory before and exactly at Winkey threshold.
    reset(); tick(1,1); tick(239,2); tick(241); assert(!ManualDown());
    reset(); tick(1,1); tick(239); tick(1,2); tick(240); assert(ManualDown());
    tick(719); assert(ManualDown()); tick(1); assert(!ManualDown());
    // Accu-Keyer immediate opposite, same-paddle only at boundary.
    reset(1); tick(1,1); tick(1,2); tick(479); assert(ManualDown());
    reset(1); tick(1,1); tick(479,1); tick(1); assert(!ManualDown());
    reset(1); tick(1,1); tick(479); tick(1,1); assert(ManualDown());
    // Box same paddle opens at key-up at 20 WPM.
    reset(2); tick(1,1); tick(239); tick(1,1); tick(240); assert(ManualDown());
    // CMOS delayed dit during dah, immediate dah during dit.
    reset(3); tick(1,2); tick(237,1); tick(723); assert(!ManualDown());
    reset(3); tick(1,2); tick(237); tick(1,1); tick(722); assert(ManualDown());
    // Squeeze release after opposite memory: A clears, B retains.
    reset(1); tick(1,3,0x14); tick(10,3,0x14); tick(470,0,0x14); assert(!ManualDown());
    reset(1); tick(1,3); tick(10,3); tick(470); assert(ManualDown());
    // Swap paddles, interlock and unsupported modes.
    reset(); tick(1,1,0x0c); tick(240,0,0x0c); assert(ManualDown());
    ManualTick(1,false,4,true,0,7); assert(!ManualActive() && !ManualDown());
    tick(100,1); assert(!ManualActive()); tick(1); tick(1,1); assert(ManualDown());
    reset(); tick(100,1,0x24); assert(ManualActive());
    // Custom immediate same-paddle memory and delayed opposite memory.
    reset(); auto custom=PaddleDefaults(); custom.profile=4; custom.threshold[0]=0; custom.threshold[6]=200;
    auto ct=PaddleCalculate(custom,50,20,240,240,720,240,240);
    ManualPublish({240,720,240,0,240,ct,ct});
    tick(1,1); tick(1,1); tick(479); assert(ManualDown());
    // Published speed change must not shorten an already committed element/gap.
    reset(); tick(1,2); tick(100,1);
    auto fast=PaddleCalculate(PaddleDefaults(),50,40,120,120,360,120,120);
    ManualPublish({120,360,120,0,120,fast,fast});
    tick(619); assert(ManualDown()); tick(1); assert(!ManualDown());
    tick(239); assert(!ManualDown()); tick(1,1); assert(ManualDown());
    tick(119); assert(ManualDown()); tick(1); assert(!ManualDown());
    // Ultimatic J25: brief eligible opposite request while original held.
    reset(); tick(1,1,0x24); tick(240,1,0x24); tick(80,3,0x24); tick(160,1,0x24);
    assert(ManualDown()); tick(719,1,0x24); assert(ManualDown()); tick(1,1,0x24); assert(!ManualDown());
    tick(240,1,0x24); assert(ManualDown()); tick(240,0,0x24); assert(!ManualDown());
    reset(); tick(1,2,0x24); tick(240,2,0x24); tick(80,3,0x24); tick(640,2,0x24);
    assert(ManualDown()); tick(240,2,0x24); assert(!ManualDown()); tick(240,2,0x24); assert(ManualDown());
    // Sustained squeeze: latest dah, then return to dit.
    reset(); tick(1,1,0x24); tick(480,3,0x24); tick(720,3,0x24); assert(!ManualDown());
    tick(240,3,0x24); tick(720,3,0x24); assert(!ManualDown());
    // Fixed priorities and undefined C7 fallback, simultaneous closure.
    for (uint8_t pin : {0x47,0x87,0xc7})
    {
        reset(); tick(1,3,0x24,0,pin); tick(240,3,0x24,0,pin);
        assert(ManualDown() == (pin != 0x87));
    }
    // Bug manual dah follows input, then immediate automatic dit.
    reset(); tick(1,2,0x34); tick(1000,3,0x34); assert(ManualDown());
    tick(1,1,0x34); assert(!ManualDown()); tick(1,1,0x34); assert(ManualDown());
    tick(240,0,0x34); assert(!ManualDown());
    // Remember a brief manual dah during automatic dit, one tick minimum.
    reset(); tick(1,1,0x34); tick(80,2,0x34); tick(400,0,0x34); assert(ManualDown());
    tick(1,0,0x34); assert(!ManualDown()); tick(1680,0,0x34); assert(!ManualActive());
    puts("manual state machine PASS");
}
