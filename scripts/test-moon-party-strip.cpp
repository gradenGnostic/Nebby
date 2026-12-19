#include "moon_party_strip.h"
#include <cassert>
#include <cstring>
#include <cstdio>

static void put16(uint8_t* p, uint16_t v){p[0]=uint8_t(v);p[1]=uint8_t(v>>8);}
static void put32(uint8_t* p, uint32_t v){for(unsigned i=0;i<4;i++)p[i]=uint8_t(v>>(8*i));}
int main(){
    uint8_t slot[0x104]{};
    put16(slot+0x08,727);          // Incineroar
    slot[0x1D]=2|(1<<1);           // form 0, female
    slot[0xEC]=79;
    put16(slot+0xF0,253);
    put16(slot+0xF2,266);
    put32(slot+0xE8,4);            // burn
    const char* name="Incineroar";
    for(unsigned i=0;i<std::strlen(name);i++)put16(slot+0x40+i*2,uint8_t(name[i]));
    auto m=MoonParty::ParseDecodedSlot(slot);
    assert(m.Valid);
    assert(m.Species==727);
    assert(m.Level==79);
    assert(m.HP==253&&m.MaxHP==266);
    assert(m.Name=="Incineroar");
    assert(m.Gender==1);
    assert(std::strcmp(MoonParty::StatusText(m.Status),"BRN")==0);
    assert(std::strcmp(MoonParty::StatusText(0),"" )==0);
    assert(std::strcmp(MoonParty::StatusText(64),"FNT")==0);

    // Invalid/empty slots must not produce a panel row.
    std::memset(slot,0,sizeof(slot));
    assert(!MoonParty::ParseDecodedSlot(slot).Valid);
    assert(MoonParty::ParseDecodedSlot(nullptr).Name.empty());
    puts("Moon party strip: decoded fields and invalid-slot guards pass");
}
