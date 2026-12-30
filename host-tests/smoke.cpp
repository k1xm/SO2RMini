#include "Keyer.h"
#include "KeyerProtocol.h"
#include <cassert>
#include <cstdio>
void ticks(int n){while(n--) KeyerTick(true);}
void cmd(int a,int b){KeyerProtocolByte(a);KeyerProtocolByte(b);}
int main(){KeyerInitialize();cmd(0,2);cmd(4,0);KeyerProtocolByte(0);cmd(24,1);ticks(1);assert(KeyerPtt() && KeyerBusy() && KeyerStatus()==0xc0);cmd(24,0);ticks(1);assert(!KeyerPtt());cmd(25,1);cmd(25,1);ticks(1);assert(KeyerDown());ticks(7999);assert(KeyerDown());ticks(1);assert(!KeyerDown());ticks(480);assert(!KeyerPtt());cmd(26,1);ticks(1);assert(!KeyerPtt() && KeyerStatus()==0xd4);ticks(3999);assert(KeyerStatus()==0xd4);ticks(1);assert(KeyerStatus()==0xc0);KeyerProtocolByte(27);ticks(1);KeyerProtocolByte('E');KeyerProtocolByte('E');ticks(1);assert(KeyerDown());ticks(240);assert(!KeyerDown());ticks(240);assert(KeyerDown());ticks(240);assert(!KeyerDown());ticks(720);assert(!KeyerPtt());cmd(24,1);ticks(1);KeyerTxAbort();assert(!KeyerPtt() && KeyerStatus()==0xc2); KeyerTxAbortComplete(); assert(KeyerStatus()==0xc0); cmd(0,11); cmd(25,1); ticks(1); assert(KeyerDown() && KeyerStatus()==0xcc); cmd(0,10); assert(KeyerStatus()==0xcc); cmd(0,11); assert(KeyerStatus()==0xcc); KeyerAbort(); ticks(480); puts("host logic checks passed");}
