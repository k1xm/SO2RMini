#include "ManualKeyer.h"
#include <vector>
#include <string>
#include <cstdio>
#include <cassert>
struct Step { unsigned mask, ticks; };
struct Case { unsigned dit, speed, profile, mode; std::vector<Step> steps; const char* expected; };
static const Case cases[] = {
#include "profile_cases.inc"
};
int main()
{
    unsigned good=0, total=0;
    for (const auto& c: cases)
    {
        PaddleProfile p; assert(ProfileFactory(c.profile,p));
        uint16_t d=c.dit;
        ManualTiming t={d,uint16_t(3*d),d,0,d,{},{}};
        ManualProfileTiming r={}; r.cancellation=p.cancellation; r.retention=p.retention;
        for (unsigned i=0;i<4;++i) { r.normal[i]=r.first[i]=ProfileResolve(p,i,c.speed,p.switchpoint,d,i<2?d:3*d,d); }
        ManualStop(); ManualAllowStart(); ManualPublishProfile(t,r);
        std::string out; unsigned width=0;
        auto tick=[&](unsigned mask) {
            ManualTick(mask,true,c.mode,false,0,0);
            if (ManualDown()) { ++width; }
            else if (width) { out+=width==d?'.':width==3*d?'-':'?'; width=0; }
        };
        for (auto s:c.steps) { for(unsigned i=0;i<s.ticks;++i) { tick(s.mask); } }
        for(unsigned i=0;i<20*d;++i) { tick(0); }
        ++total; if(out==c.expected) { ++good; } else { std::printf("case %u expected %s got %s\n",total,c.expected,out.c_str()); }
    }
    std::printf("actual manual engine %u/%u\n",good,total);
    return good!=total;
}
