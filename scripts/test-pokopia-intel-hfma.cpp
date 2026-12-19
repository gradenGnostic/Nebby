// SPDX-License-Identifier: GPL-3.0-or-later
// Hand-authored synthetic ISA only. Build with C++20 and the overlay Eglantine include path.
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>
#include "shader_recompiler/frontend/ampere/lower_to_maxwell.h"
using Shader::Ampere::Instruction;
using Shader::Ampere::LoweredProgram;
using Shader::Ampere::LowerToMaxwell;

static Instruction stop() { return {{0x794d, 0, 0x03800000, 0}}; }
static Instruction hfma(u32 swizzle = 2, bool negate = false, u32 predicate = 7) {
    // HFMA2 R6, R3.H0_H0, {2,2}, [+/-]|R5|.<swizzle>.
    return {{0x831U | (predicate << 12) | (6U << 16) | (3U << 24),
             0x40004000U, 5U | (2U << 10) | (swizzle << 17) | (1U << 19) |
             (u32{negate} << 20), 0}};
}
static auto lower(Instruction i) { return LowerToMaxwell(std::vector<Instruction>{i, stop()}); }
static double half(u32 bits) {
    const u16 b = bits;
    _Float16 h;
    std::memcpy(&h, &b, sizeof(h));
    return double(h);
}
static u32 pack(double value) {
    const _Float16 h = static_cast<_Float16>(value);
    u16 bits;
    std::memcpy(&bits, &h, sizeof(bits));
    return bits;
}
static u32 lane(u32 value, u32 swizzle, u32 index) {
    assert(swizzle != 1); // F32 source remains unsupported by this repair.
    return (value >> (16 * (swizzle == 3 || (swizzle == 0 && index)))) & 0xffff;
}
static bool equal_half(u32 a, u32 b) {
    return a == b || (std::isnan(half(a)) && std::isnan(half(b)));
}
static bool active(u32 predicate, bool p0) {
    return predicate == 7 || (p0 != bool(predicate & 8));
}
static u32 reference(u32 a, u32 c, u32 swizzle, bool negate) {
    u32 out = 0;
    for (u32 index = 0; index < 2; ++index) {
        u32 cb = lane(c, swizzle, index) & 0x7fff;
        if (negate) cb ^= 0x8000;
        out |= pack(std::fma(half(a & 0xffff), 2.0, half(cb))) << (16 * index);
    }
    return out;
}
// Decode the emitted target operations independently, including scratch register
// writes and execution predicates. Double is exact for the tested finite sum
// (half +/- 1), with a single binary16 rounding after the fused arithmetic.
static u32 execute(const LoweredProgram& program, u32 a, u32 c, bool p0, u32 dest = 6) {
    u32 r[256]{};
    r[3] = a;
    r[5] = c;
    r[6] = 0xdeadbeef;
    for (u64 w : program.instructions) {
        if (!active((w >> 16) & 15, p0)) continue;
        const u32 d = w & 255;
        if ((w >> 56) == 1) { // MOV32I
            r[d] = (w >> 20) & 0xffffffffU;
        } else if ((w >> 56) == 4) { // LOP32I.AND
            assert(((w >> 53) & 3) == 0);
            r[d] = r[(w >> 8) & 255] & u32(w >> 20);
        } else if ((w >> 56) == 0x5d) { // HFMA2
            const u32 av = r[(w >> 8) & 255], bv = r[(w >> 20) & 255], cv = r[(w >> 39) & 255];
            u32 out = 0;
            for (u32 index = 0; index < 2; ++index) {
                u32 ab = lane(av, (w >> 47) & 3, index);
                const u32 bb = lane(bv, (w >> 28) & 3, index);
                u32 cb = lane(cv, (w >> 35) & 3, index);
                if ((w >> 31) & 1) ab ^= 0x8000;
                if ((w >> 30) & 1) cb ^= 0x8000;
                out |= pack(std::fma(half(ab), half(bb), half(cb))) << (16 * index);
            }
            r[d] = out;
        } else {
            assert((w >> 56) == 0xe3); // EXIT
        }
    }
    return r[dest];
}
int main() {
    unsigned long cases = 0;
    for (u32 swizzle : {0U, 2U, 3U}) for (bool negate : {false, true})
        for (u32 predicate : {7U, 0U, 8U}) {
            const auto p = lower(hfma(swizzle, negate, predicate));
            assert(p && p.instructions.size() == 4);
            const u64 mask = p.instructions[1];
            assert((mask & 255) == 252 && ((mask >> 8) & 255) == 5);
            assert(u32(mask >> 20) == 0x7fff7fffU);
            for (u32 bits = 0; bits < 65536; ++bits) {
                const u32 c = bits | ((bits ^ 0xb531U) << 16);
                for (bool p0 : {false, true}) {
                    const u32 got = execute(p, 0x3c003800, c, p0);
                    const u32 expected = active(predicate, p0) ? reference(0x3c003800, c, swizzle, negate) : 0xdeadbeef;
                    assert(equal_half(got & 0xffff, expected & 0xffff));
                    assert(equal_half(got >> 16, expected >> 16));
                    ++cases;
                }
            }
        }
    // Destination aliasing must consume the original C before overwriting it.
    auto i = hfma();
    i.words[0] = (i.words[0] & ~(255U << 16)) | (5U << 16);
    auto p = lower(i);
    assert(p && execute(p, 0x3800, 0xc000bc00, false, 5) == reference(0x3800, 0xc000bc00, 2, false));
    // A abs and C abs use separate scratch registers.
    i = hfma(); i.words[2] |= 1U << 9;
    p = lower(i);
    assert(p && execute(p, 0xb800, 0xc000bc00, false) == reference(0x3800, 0xc000bc00, 2, false));
    i = hfma(); i.words[2] |= 255U;
    p = lower(i);
    assert(p && execute(p, 0x3800, 0xc000bc00, false) == reference(0x3800, 0, 2, false));
    assert(!lower(hfma(1))); // C interpreted as F32
    i = hfma(); i.words[2] |= 1U << 21; assert(!lower(i)); // BF16
    i = hfma(); i.words[2] |= 1U << 14; assert(!lower(i)); // float output
    i = hfma(); i.words[2] = (i.words[2] & ~255U) | 252U; assert(!lower(i)); // native scratch alias
    for (u32 opcode : {0x231U, 0x431U, 0x631U, 0xa31U}) {
        i = hfma(); i.words[0] = (i.words[0] & ~0xfffU) | opcode;
        i.words[1] = 7; assert(!lower(i)); // other C-abs source forms
    }
    i = hfma(); i.words[0] = (i.words[0] & ~0xfffU) | 0x231;
    i.words[1] = 7U | (1U << 30); assert(!lower(i)); // B abs
    std::printf("HFMA C-abs: %lu semantic cases plus aliasing, scratch, RZ and negative cases passed\n", cases);
}
