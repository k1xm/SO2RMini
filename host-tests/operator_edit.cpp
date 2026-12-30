#include "Keyer.h"
#include "KeyerProtocol.h"
#include "Configuration.h"
#include "PaddleMemory.h"
#include <cassert>
#include <cstdio>
static void cmd(uint8_t a,uint8_t b) { KeyerProtocolByte(a); KeyerProtocolByte(b); }
static void edit(uint8_t field,uint8_t value)
{
    Configuration c=ConfigurationGet();
    c.keyer[field]=value;
    ConfigurationSet(c);
    KeyerOperatorEdit(field,value);
}
static void send(unsigned dit,unsigned dah,unsigned gap,unsigned lead,unsigned tail=0)
{
    KeyerProtocolByte('A');
    unsigned n=0, widths[2]={0,0}, starts[2]={0,0}, ends[2]={0,0};
    unsigned pttStart=0, pttEnd=0;
    bool prev=false, prevPtt=false;
    for(unsigned t=1;t<10000;++t)
    {
        KeyerManualService(); KeyerTick(true);
        bool d=KeyerDown(), p=KeyerPtt();
        if(p&&!prevPtt) pttStart=t;
        if(!p&&prevPtt) pttEnd=t;
        if(d&&!prev) { assert(n<2); starts[n]=t; }
        if(!d&&prev) { ends[n]=t; widths[n]=t-starts[n]; ++n; }
        prev=d; prevPtt=p;
    }
    assert(n==2 && pttStart && pttEnd);
    assert(widths[0]==dit && widths[1]==dah);
    assert(starts[1]-ends[0]==gap);
    assert(starts[0]-pttStart==lead);
    assert(pttEnd-ends[1]==gap+2* (dit+gap)/2+tail); // character spacing
}
int main()
{
    KeyerInitialize(); KeyerOperatorApply(); cmd(0,2); cmd(2,30);
    send(160,480,160,0);
    edit(9,3); send(160,480,160,120);
    cmd(2,30); send(160,480,160,120);
    edit(9,0); send(160,480,160,0);
    cmd(3,60); cmd(23,60); edit(9,3); send(192,608,128,120);
    cmd(4,2); KeyerProtocolByte(4); edit(9,3); send(192,608,128,120,160);
    edit(10,1); send(192,608,128,120,40);
    SelectProfile(3); EditProfile(15,10); send(192,608,128,120,40);
    edit(4,50); send(160,576,160,120,40);
    cmd(3,60); send(192,608,128,120,40);
    edit(0,20); send(288,912,192,120,40);
    cmd(0,3); cmd(0,2); cmd(2,30); send(160,480,160,120,40);
    puts("operator edit timing regression PASS");
}
