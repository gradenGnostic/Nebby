// SPDX-License-Identifier: GPL-3.0-or-later
// Synthetic ISA cases; build with C++20 and the Intel overlay's Eglantine include directory.
#include <cassert>
#include <cstdio>
#include <vector>
#include "shader_recompiler/frontend/ampere/lower_to_maxwell.h"
using Shader::Ampere::Instruction;
using Shader::Ampere::LowerToMaxwell;
static Instruction stop() { return {{0x794d, 0, 0x03800000, 0}}; }
static Instruction f2i(unsigned lane, unsigned dst=1, unsigned pred=7) {
    return {{0x305 | pred<<12 | dst<<16, 7 | lane<<28, 0x0010f000, 0}};
}
static auto lower(Instruction i) { return LowerToMaxwell(std::vector<Instruction>{i,stop()}); }
static std::vector<Instruction> callee(Instruction body) {
    std::vector<Instruction> c{{{0x147802,32,0xf00,0}},{{0x7944,16,0x03c00000,0}},stop(),body,{{0x157802,0,0xf00,0}}};
    const s64 disp=-s64(c.size()+1)*16;
    c.push_back({{0x14007950,static_cast<u32>(disp),0x03c00000|static_cast<u32>((u64(disp)>>32)&0x3ffff),0}});
    return c;
}
int main() {
    for(unsigned lane : {0u,1u}) for(unsigned dst : {1u,13u}) for(unsigned pred : {0u,7u,8u}) {
        const auto r=lower(f2i(lane,dst,pred)); assert(r);
        unsigned extracts=0, converts=0;
        for(u64 w:r.instructions) {
            if((w&0xfff8000000000000ULL)==0x5ca8000000000000ULL) {
                ++extracts; assert(((w>>16)&15)==pred); assert(((w>>20)&255)==7);
                assert(((w>>8)&3)==2 && ((w>>10)&3)==1);
                assert(((w>>41)&1)==lane); assert(!((w>>45)&1) && !((w>>49)&1));
            }
            if((w&0xfff0000000000000ULL)==0x5cb0000000000000ULL) {
                ++converts; assert((w&255)==dst && ((w>>16)&15)==pred);
                assert(((w>>8)&3)==2 && ((w>>10)&3)==2 && ((w>>39)&3)==3);
            }
        }
        assert(extracts==1 && converts==1);
    }
    for(unsigned lane:{2u,3u}) assert(!lower(f2i(lane)));
    for(unsigned bit:{8u,27u,29u,30u,31u}) {
        auto i=f2i(0); i.words[1]|=1u<<bit; assert(!lower(i));
    }
    auto single=f2i(1); single.words[2]=0x0020f000; assert(!lower(single));
    for(unsigned lane:{0u,1u}) {
        const auto r=LowerToMaxwell(callee(f2i(lane))); assert(r);
        assert(r.instructions.back()==0xe32000000007000fULL);
    }
    auto c=callee(f2i(0,20)); assert(!LowerToMaxwell(c)); // link overwrite
    c=callee(f2i(0)); c[c.size()-2].words[1]=1; assert(!LowerToMaxwell(c));
    c=callee(f2i(0)); c.back().words[1]+=16; assert(!LowerToMaxwell(c));
    std::puts("FP16 F2I lane and linkage regression tests passed");
}
