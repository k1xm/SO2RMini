#include "ManualKeyer.h"
#include <cassert>
#include <cstdio>
#include <string>

static unsigned checks;

// Time zero is selection/PTT assertion. Record actual physical CW widths.
static std::string run(unsigned lead, unsigned rule, unsigned threshold, unsigned start, unsigned end, unsigned mask = 1, unsigned mode = 0, bool retention = false, unsigned initial = 2, unsigned cancellation = 1, unsigned dit = 160)
{
    ManualStop();
    ManualAllowStart();
    ManualTiming timing = {uint16_t(dit),uint16_t(3*dit),uint16_t(dit),0,uint16_t(dit),{},{}};
    ManualProfileTiming profile = {};
    profile.cancellation = cancellation;
    profile.retention = retention;
    for (unsigned i = 0; i < 4; ++i)
    {
        profile.normal[i] = profile.first[i] = {uint16_t(threshold),uint8_t(rule)};
    }
    ManualPublishProfile(timing,profile);
    std::string out;
    unsigned width = 0;
    unsigned firstDown = 99999;
    for (unsigned t = 0; t < 4000; ++t)
    {
        unsigned p = t < 8 ? initial : (t >= start && t < end ? mask : 0);
        ManualTick(p,true,mode,true,lead,0);
        if (ManualDown())
        {
            if (firstDown == 99999) { firstDown = t; }
            ++width;
        }
        else if (width)
        {
            assert(width == dit || width == 3*dit);
            out += width == dit ? '.' : '-';
            width = 0;
        }
    }
    assert(firstDown == 40 * lead);
    assert(!ManualPtt());
    ++checks;
    return out;
}

int main()
{
    // Hardware test 28B, in 250 us ticks.
    assert(run(3,1,160,80,100) == "-");
    assert(run(3,1,160,136,152) == "-");
    assert(run(3,1,160,180,200) == "-.");
    assert(run(3,1,160,300,320) == "-.");
    // All rules: early pulse, crossing threshold, late pulse, during lead.
    const char* expected[4][3] = {{"-","-","-"},{"-","-.","-."},{"-","-","-."},{"-.","-.","-."}};
    for (unsigned rule = 0; rule < 4; ++rule)
    {
        assert(run(3,rule,80,20,30) == expected[rule][0]);
        assert(run(3,rule,80,70,90) == expected[rule][1]);
        assert(run(3,rule,80,90,100) == expected[rule][2]);
    }
    // Same-paddle memory, long lead, and no-lead reference.
    assert(run(3,1,80,90,100,2) == "--");
    assert(run(3,1,80,20,30,2) == "-");
    assert(run(20,1,640,650,660) == "-.");
    assert(run(0,1,160,180,200) == "-.");
    // Initial squeeze: physical and request cancellation versus mode B.
    for (unsigned policy = 0; policy < 2; ++policy)
    {
        for (unsigned retain = 0; retain < 2; ++retain)
        {
            assert(run(3,1,0,20,30,2,0x10,retain,3,policy) == ".");
            assert(run(3,1,0,20,30,2,0,retain,3,policy) == ".-");
        }
    }
    // At approximately 99 WPM, lead exceeds a dit and its gap.
    assert(run(3,1,48,60,70,2,0,false,1,1,48) == ".-");
    // Abort during lead must not emit CW or leave PTT asserted.
    ManualStop();
    ManualAllowStart();
    ManualTick(2,true,0,true,3,0);
    assert(ManualPtt() && !ManualDown());
    ManualAbort(0);
    assert(!ManualPtt() && !ManualDown() && !ManualActive());
    ++checks;
    std::printf("manual PTT lead regression %u cases PASS\n",checks);
}
