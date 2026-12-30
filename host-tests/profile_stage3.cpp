#include "Keyer.h"
#include "ManualKeyer.h"
#include "Configuration.h"
#include <cassert>
#include <cstdio>
#include <string>
static std::string Run(uint8_t profile, uint8_t mode)
{
    ManualStop(); ManualAllowStart();
    SelectProfile(profile+2);
    KeyerSetSpeed(20); KeyerSetMode(mode); KeyerManualService();
    std::string out; unsigned width = 0;
    for (unsigned i=0; i<5000; ++i)
    {
        uint8_t mask = i<4 ? 1 : i>=20 && i<40 ? 2 : 0;
        KeyerManualTick(mask,true);
        if (ManualDown()) { ++width; }
        else if (width) { out += width==240 ? '.' : width==720 ? '-' : '?'; width=0; }
    }
    return out;
}
int main()
{
    KeyerInitialize();
    assert(Run(0,0)==".");
    assert(Run(1,0)==".-");
    assert(Run(0,0)==".");
    puts("foreground profile selection and publication PASS");
}
