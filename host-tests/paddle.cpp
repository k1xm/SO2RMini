#include "PaddleMemory.h"
#include <cassert>
#include <cstdio>
int main()
{
    auto p=PaddleDefaults(); assert(PaddleSettingsValid(p));
    auto t=PaddleCalculate(p,50,20,240,240,720,240,240);
    assert(t.dd==480 && t.dh==240 && t.hd==240 && t.hh==960);
    p.profile=3; t=PaddleCalculate(p,50,20,240,250,750,230,230); assert(t.hd==248 && t.dh==0);
    p.profile=2; auto c=p; c.profile=4;
    c.threshold[0]=c.threshold[3]=997; c.threshold[1]=c.threshold[4]=998;
    c.transition[0]=21; c.transition[1]=42; c.transition[2]=40; c.transition[3]=44;
    for(int w=5;w<=99;++w) { auto a=PaddleCalculate(p,50,w,240,250,750,230,230); auto b=PaddleCalculate(c,50,w,240,250,750,230,230); assert(a.dd==b.dd && a.hh==b.hh && a.dh==b.dh && a.hd==b.hd); }
    assert(!PaddleValueValid(401)); assert(PaddleValueValid(533));
    PaddleSetSwitch(10); assert(PaddleCurrentSwitch()==10); PaddleSetSwitch(0); assert(PaddleCurrentSwitch()==50);
    puts("paddle thresholds PASS");
}
