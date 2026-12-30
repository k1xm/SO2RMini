// Copyright (c) 2026 Paul Young, K1XM
// SPDX-License-Identifier: BSD-3-Clause
#include "PaddleProfile.h"

static bool SpeedValid(int32_t v) { return v == 0 || (v >= 5 && v <= 99); }
bool ProfileValid(const PaddleProfile& p)
{
    if (p.switchpoint < 10 || p.switchpoint > 90 || p.cancellation > 1 || p.retention > 1) { return false; }
    for (const auto& t : p.transition) {
        if (!SpeedValid(t.speed[0]) || !SpeedValid(t.speed[1]) || (t.speed[0] && t.speed[1] && t.speed[0] >= t.speed[1])) { return false; }
        for (const auto& r : t.region) {
            if (r.rule > 3 || r.reference > 4 || r.percent > 400) { return false; }
        }
    }
    return true;
}
static MemoryTransition Fixed(MemoryThreshold r) { return {{0,0},{r,r,r}}; }
bool ProfileFactory(uint8_t id, PaddleProfile& p)
{
    if (id < 2 || id > 6) { return false; }
    const MemoryThreshold end = {1,3,100,0}, now = {1,0,0,0}, sw = {1,4,100,0}, late = {1,3,100,-80};
    p = {50,1,0,{Fixed(end),Fixed(now),Fixed(now),Fixed(end)}};
    if (id == 2) { p.transition[1] = p.transition[2] = Fixed(sw); p.retention = 1; }
    if (id == 4) {
        p.cancellation = 0;
        p.transition[0] = {{21,42},{{1,2,0,0},{1,2,50,0},end}};
        p.transition[3] = {{40,44},{{1,2,0,0},{1,2,50,0},end}};
    }
    if (id == 5) { p.transition[2] = Fixed({1,1,33,0}); }
    if (id == 6) { p.transition[0] = p.transition[3] = Fixed(late); p.retention = 1; }
    return true;
}
bool ProfileGet(const PaddleProfile& p, uint8_t id, int32_t& v)
{
    if (id < 3) { v = id == 0 ? p.switchpoint : id == 1 ? p.cancellation : p.retention; return true; }
    if (id < 10 || id > 65) { return false; }
    const auto& t = p.transition[(id-10)/14]; uint8_t f = (id-10)%14;
    if (f < 2) { v = t.speed[f]; return true; }
    const auto& r = t.region[(f-2)/4];
    switch ((f-2)%4) { case 0: v=r.rule; break; case 1: v=r.reference; break; case 2: v=r.percent; break; default: v=r.offset; break; }
    return true;
}
bool ProfileSet(PaddleProfile& p, uint8_t id, int32_t v)
{
    if (id == 0) { if (v<10 || v>90) { return false; } p.switchpoint=v; return true; }
    if (id < 3) { if (v<0 || v>1) { return false; } (id==1?p.cancellation:p.retention)=v; return true; }
    if (id<10 || id>65) { return false; }
    auto& t=p.transition[(id-10)/14]; uint8_t f=(id-10)%14;
    if (f<2) {
        if (!SpeedValid(v) || (v && t.speed[1-f] && (f==0 ? v>=t.speed[1] : v<=t.speed[0]))) { return false; }
        t.speed[f]=v; return true;
    }
    auto& r=t.region[(f-2)/4];
    switch ((f-2)%4) {
        case 0: if (v<0 || v>3) { return false; } r.rule=v; break;
        case 1: if (v<0 || v>4) { return false; } r.reference=v; break;
        case 2: if (v<0 || v>400) { return false; } r.percent=v; break;
        default: if (v<-32768 || v>32767) { return false; } r.offset=v; break;
    }
    return true;
}
void ProfileEncode(const PaddleProfile& p, uint8_t* b)
{
    *b++=p.switchpoint; *b++=p.cancellation; *b++=p.retention;
    for (const auto& t:p.transition) {
        *b++=t.speed[0]; *b++=t.speed[1];
        for (const auto& r:t.region) {
            *b++=r.rule; *b++=r.reference; *b++=r.percent; *b++=r.percent>>8;
            uint16_t o=static_cast<uint16_t>(r.offset); *b++=o; *b++=o>>8;
        }
    }
}
bool ProfileDecode(const uint8_t* b, PaddleProfile& p)
{
    PaddleProfile q; q.switchpoint=*b++; q.cancellation=*b++; q.retention=*b++;
    for (auto& t:q.transition) {
        t.speed[0]=*b++; t.speed[1]=*b++;
        for (auto& r:t.region) {
            r.rule=*b++; r.reference=*b++; r.percent=b[0]|(uint16_t(b[1])<<8); b+=2;
            uint16_t o=b[0]|(uint16_t(b[1])<<8); b+=2; r.offset=o<=32767?int32_t(o):int32_t(o)-65536;
        }
    }
    if (!ProfileValid(q)) { return false; } p=q; return true;
}
ResolvedMemory ProfileResolve(const PaddleProfile& p, uint8_t transition, uint8_t speed, uint8_t effectiveSwitch, uint16_t dit, uint16_t down, uint16_t gap)
{
    const auto& t=p.transition[transition];
    const auto& r=t.region[t.speed[1] && speed>=t.speed[1]?2:t.speed[0] && speed>=t.speed[0]?1:0];
    int32_t cycle=int32_t(down)+gap, base=0, length=dit, numerator, divisor=100;
    switch (r.reference) { case 1: length=down; break; case 2: base=down; length=gap; break; case 3: length=cycle; break; }
    if (r.reference==4) {
        // Reduce the scale before multiplication: denominator 5000. Use 64 bits
        // for the full public uint16_t input domain, not just normal CW timings.
        int64_t n=int64_t(r.percent)*dit*effectiveSwitch+int64_t(r.offset)*2000;
        int64_t q=n/5000+(n%5000>0); if(q<0) { q=0; } if(q>cycle) { q=cycle; } if(q>65535) { q=65535; }
        return {uint16_t(q),r.rule};
    }
    numerator=int32_t(r.percent)*length+40L*r.offset;
    int32_t q=base+numerator/divisor+(numerator%divisor>0);
    if(q<0) { q=0; } if(q>cycle) { q=cycle; } if(q>65535) { q=65535; }
    return {uint16_t(q),r.rule};
}
