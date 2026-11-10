// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#include <string.h>
#include <ucontext.h>
// Linux ARM64's reserved signal records contain ESR_EL1. Preserve the x86
// convention used by the existing memory hook: bit1 write, bit4 instruction.
static inline long pokopia_android_fault_flags(const ucontext_t *context) {
    const unsigned char *records=(const unsigned char *)context->uc_mcontext.__reserved;
    size_t limit=sizeof context->uc_mcontext.__reserved;
    for(size_t at=0;at+8<=limit;) {
        uint32_t magic,size;
        memcpy(&magic,records+at,4);memcpy(&size,records+at+4,4);
        if(size<8 || size>limit-at)break;
        if(magic==0x45535201u && size>=16) {
            uint64_t esr;memcpy(&esr,records+at+8,8);
            unsigned ec=(unsigned)(esr>>26)&63;
            if(ec==0x24 || ec==0x25)return (esr&(1ull<<6))?2:0;
            if(ec==0x20 || ec==0x21)return 16;
            return 0;
        }
        at+=size;
    }
    return 0;
}
