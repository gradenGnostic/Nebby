#include "flush_ranges.h"
#include <assert.h>
#include <stdio.h>
static int covered(FlushRange *r,unsigned n,uint64_t p){for(unsigned i=0;i<n;i++)if(r[i].lo<=p&&p<r[i].hi)return 1;return 0;}
int main(void){
    FlushRange ranges[FLUSH_RANGE_CAP];unsigned n=0;
    flush_range_add(ranges,&n,0,10);flush_range_add(ranges,&n,1000,1010);
    assert(n==2&&covered(ranges,n,5)&&covered(ranges,n,1005)&&!covered(ranges,n,500));
    flush_range_add(ranges,&n,8,1002);assert(n==1&&ranges[0].lo==0&&ranges[0].hi==1010);
    n=0;for(unsigned i=0;i<100;i++){flush_range_add(ranges,&n,i*100,i*100+5);assert(n<=FLUSH_RANGE_CAP);for(unsigned j=0;j<=i;j++)for(unsigned k=0;k<5;k++)assert(covered(ranges,n,j*100+k));}
    n=0;unsigned char reference[4096]={0};unsigned random=1;
    for(unsigned trial=0;trial<2000;trial++){
        random=random*1664525u+1013904223u;unsigned a=random%4096;
        random=random*1664525u+1013904223u;unsigned b=a+random%(4097-a);
        flush_range_add(ranges,&n,a,b);for(unsigned k=a;k<b;k++)reference[k]=1;
        for(unsigned k=0;k<4096;k++)if(reference[k])assert(covered(ranges,n,k));
    }
    puts("FLUSH_RANGES: PASS (disjoint gaps preserved, transitive merges, overflow coverage, randomized writes)");
}
