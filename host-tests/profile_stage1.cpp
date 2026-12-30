#include <initializer_list>
#include "PaddleProfile.h"
#include <cassert>
#include <cstdio>
#include <cmath>
#include <cstring>
int main() {
 unsigned long n=0;
 for(int id=2;id<=6;++id) {
  PaddleProfile p,q; assert(ProfileFactory(id,p)&&ProfileValid(p)); uint8_t b[83],c[83]; ProfileEncode(p,b); assert(ProfileDecode(b,q)); ProfileEncode(q,c); assert(!memcmp(b,c,83));
  for(int k=0;k<100;++k) { int32_t v; if(ProfileGet(p,k,v)) { assert(ProfileSet(q,k,v)); ++n; } }
  b[0]=0; assert(!ProfileDecode(b,q)); ProfileEncode(q,c); assert(c[0]==50);
 }
 PaddleProfile p; ProfileFactory(2,p);
 for(int ref=0;ref<5;++ref) for(int pct: {0,1,33,50,100,400}) for(int off: {-32768,-80,-1,0,1,32767}) for(int d: {48,120,240,960,65535}) for(int sw: {10,50,90}) {
  assert(ProfileSet(p,13,ref)&&ProfileSet(p,14,pct)&&ProfileSet(p,15,off));
  int e=d,s=d; double base=ref==2?e:0, len=ref==0?d:ref==1?e:ref==2?s:ref==3?e+s:d*sw/50.0;
  double x=ceil(base+pct*len/100.0+off*0.4-1e-9); if(x<0)x=0; if(x>e+s)x=e+s; if(x>65535)x=65535;
  assert(ProfileResolve(p,0,20,sw,d,e,s).ticks==x); ++n;
 }
 printf("%lu checks passed\n",n);
}
