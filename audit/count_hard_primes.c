#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
/* independent segmented sieve: count primes p in [lo,hi] with p mod 840 in {1,121,169,289,361,529} */
int main(int c,char**v){ uint64_t lo=strtoull(v[1],0,10), hi=strtoull(v[2],0,10);
  uint64_t r=(uint64_t)sqrtl((long double)hi)+2; char*s=calloc(r+1,1); uint32_t*ps=malloc(sizeof(uint32_t)*(r/2+10)); int np=0;
  for(uint64_t i=2;i<=r;i++) if(!s[i]){ ps[np++]=i; for(uint64_t j=i*i;j<=r;j+=i) s[j]=1; }
  const uint64_t SEG=1<<24; char*seg=malloc(SEG); uint64_t cnt=0;
  for(uint64_t a=lo;a<=hi;a+=SEG){ uint64_t b=a+SEG-1; if(b>hi) b=hi; memset(seg,0,b-a+1);
    for(int k=0;k<np;k++){ uint64_t p=ps[k]; if(p*p>b) break; uint64_t st=((a+p-1)/p)*p; if(st<p*p) st=p*p; for(uint64_t j=st;j<=b;j+=p) seg[j-a]=1; }
    for(uint64_t n=a;n<=b;n++) if(!seg[n-a] && n>=2){ uint64_t m=n%840; if(m==1||m==121||m==169||m==289||m==361||m==529) cnt++; }
    if(b==hi) break; }
  printf("%llu\n",(unsigned long long)cnt); return 0; }
