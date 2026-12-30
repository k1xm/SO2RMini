#include "ManualKeyer.h"
#include "Morse.h"
#include <cassert>
#include <cstdio>
static void tick(unsigned n, uint8_t p=0, uint8_t mode=0x44)
{
    while (n--) { ManualTick(p,true,mode,true,0,7); }
}
static void reset()
{
    ManualStop(); ManualEchoReset(); tick(1);
    auto t=PaddleCalculate(PaddleDefaults(),50,20,240,240,720,240,240);
    ManualPublish({240,720,240,0,240,t,t});
}
static void expect(uint8_t c)
{
    uint8_t token; assert(ManualEchoRead(token)); assert(MorseDecode(token)==c);
}
static void empty()
{
    uint8_t token; assert(!ManualEchoRead(token));
}
int main()
{
    reset(); tick(1,1); tick(240); tick(479); empty(); tick(1); expect('E');
    tick(1199); empty(); tick(1); expect(' '); tick(3000); empty();
    reset(); tick(1,1); tick(240); tick(439); tick(1,1); tick(240); tick(480); expect('I');
    reset(); tick(1,1); tick(240); tick(520); expect('E'); tick(1,1); tick(240); tick(480); expect('E');
    reset(); tick(1,2,0x40); tick(720,0,0x40); tick(480,0,0x40); expect('T');
    reset(); tick(1,1,4); tick(2000,0,4); empty();
    reset(); tick(1,2,0x74); tick(80,2,0x74); tick(1,0,0x74); tick(480,0,0x74); expect('T');
    reset(); tick(1,1); tick(240); ManualStop(); tick(2000); empty();
    assert(MorseDecode(MorseLookup(':'))==':'); assert(MorseDecode(MorseLookup(';'))==';');
    assert(MorseDecode(MorseLookup('>'))=='>');
    puts("paddle echo PASS");
}
