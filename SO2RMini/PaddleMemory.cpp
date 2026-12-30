#include "PaddleMemory.h"
static uint8_t currentSwitch = 50;
PaddleSettings PaddleDefaults()
{
    return {0, 50, {999,999,999,999,999,999,0,0}, {0,0,0,0}};
}
bool PaddleValueValid(uint16_t v)
{
    return v <= 400 || (v >= 500 && v <= 600) || (v >= 997 && v <= 999);
}
bool PaddleSettingsValid(const PaddleSettings& p)
{
    if (p.profile > 4 || p.switchpoint < 10 || p.switchpoint > 90) { return false; }
    for (uint8_t i=0; i<8; ++i) { if (!PaddleValueValid(p.threshold[i])) { return false; } }
    for (uint8_t i=0; i<4; ++i) { if (p.transition[i] && (p.transition[i]<5 || p.transition[i]>99)) { return false; } }
    for (uint8_t i=0; i<4; i+=2) { if (p.transition[i] && p.transition[i+1] && p.transition[i]>=p.transition[i+1]) { return false; } }
    return true;
}
void PaddleSetSwitch(uint8_t v) { if (v <= 90) { currentSwitch = v < 10 ? 50 : v; } }
void PaddleRestoreSwitch(uint8_t v) { currentSwitch = v; }
uint8_t PaddleCurrentSwitch() { return currentSwitch; }
static uint16_t Resolve(uint16_t v, uint16_t dit, uint16_t down, uint16_t gap)
{
    uint32_t end = uint32_t(down)+gap, t;
    if (v==997) { t=down; }
    else if (v==998) { t=uint32_t(down)+(gap+1UL)/2; }
    else if (v==999) { t=end; }
    else if (v>=500) { t=(uint32_t(v-500)*down+99)/100; }
    else { t=(uint32_t(v)*dit+99)/100; }
    if (t>end) { t=end; }
    return t>65535UL ? 65535 : uint16_t(t);
}
static uint16_t Region(const PaddleSettings& p, uint8_t wpm, uint8_t i, uint8_t j)
{
    if (p.transition[j+1] && wpm>=p.transition[j+1]) { return p.threshold[i+2]; }
    if (p.transition[j] && wpm>=p.transition[j]) { return p.threshold[i+1]; }
    return p.threshold[i];
}
PaddleThresholds PaddleCalculate(const PaddleSettings& p, uint8_t s, uint8_t wpm, uint16_t dit, uint16_t dd, uint16_t hd, uint16_t dg, uint16_t hg)
{
    uint16_t a=999,b=0,c=0,d=999;
    switch(p.profile)
    {
        case 0: b=c=2U*s; break;
        case 2: a=wpm<=20?997:wpm<=41?998:999; d=wpm<=39?997:wpm<=43?998:999; break;
        case 3: c=533; break;
        case 4: a=Region(p,wpm,0,0); d=Region(p,wpm,3,2); b=p.threshold[6]; c=p.threshold[7]; break;
    }
    return {Resolve(a,dit,dd,dg),Resolve(b,dit,dd,dg),Resolve(c,dit,hd,hg),Resolve(d,dit,hd,hg)};
}
