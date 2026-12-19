// SPDX-License-Identifier: GPL-3.0-or-later
// Synthetic ISA tests. Build with C++20 and the overlay third_party/eglantine include path.
#include <cassert>
#include <cstdio>
#include <vector>
#include "shader_recompiler/frontend/ampere/lower_to_maxwell.h"
using Shader::Ampere::Instruction;
using Shader::Ampere::LowerToMaxwell;

static Instruction exit_instruction() { return {{0x794d, 0, 0x03800000, 0}}; }
static auto lower(Instruction i) {
    return LowerToMaxwell(std::vector<Instruction>{i, exit_instruction()});
}
static void require(const Shader::Ampere::LoweredProgram& r) {
    if (!r) std::fprintf(stderr, "offset %u: %.*s\n", r.error_offset, int(r.error.size()), r.error.data());
    assert(r);
}
static Instruction atomic(s32 offset, u32 pred) {
    return {{0x3a8 | (pred << 12) | (3u << 16),
             18u | ((static_cast<u32>(offset) & 0xffffff) << 8), 0x001ee100, 0}};
}
static void atomic_tests() {
    for (s32 offset : {-(1 << 19), -4, 0, 4, (1 << 19) - 1}) {
        for (u32 pred : {0u, 7u, 8u}) {
            auto r = lower(atomic(offset, pred));
            require(r);
            assert(r.instructions.size() == 2);
            const u64 w = r.instructions[0];
            assert((w >> 52) == 0xed0); // ATOM.ADD.U32
            assert((w & 255) == 3);
            assert(((w >> 8) & 255) == 0);
            assert(((w >> 16) & 15) == pred);
            assert(((w >> 20) & 255) == 18);
            assert(((w >> 48) & 1) == 1); // 64-bit address pair
            const s32 lowered_offset = static_cast<s32>((w >> 28) << 12) >> 12;
            assert(lowered_offset == offset);
            // Effective addresses must agree, including low-word carry/borrow.
            for (u64 address : {0x100000000ULL, 0x1fffffffcULL, 0xffffffffffffffffULL})
                assert(address + s64(lowered_offset) == address + s64(offset));
        }
    }
    for (s32 offset : {-(1 << 19) - 1, 1 << 19}) assert(!lower(atomic(offset, 7)));
    auto i = atomic(4, 7);
    i.words[0] |= 1u << 24; // unaligned address register pair
    assert(!lower(i));
    i = atomic(4, 7);
    i.words[2] ^= 1u << 17; // predicate output is no longer PT
    assert(!lower(i));
}

static Instruction shift(bool wrap, u32 pred) {
    // SHF.L[.W].U32.HI R7, RZ, R6, c[3][0x1c].
    return {{0xff070619u | (pred << 12), 0x00c00700, 0x00010606u | (wrap ? 0x800u : 0), 0}};
}
static void shift_tests() {
    for (bool wrap : {false, true}) for (u32 pred : {1u, 7u, 9u}) {
        auto r = lower(shift(wrap, pred));
        require(r);
        assert(r.instructions.size() == 3);
        const u64 load = r.instructions[0], shl = r.instructions[1];
        assert((load >> 48) == 0x4c98); // MOV from cbuf
        assert((load & 255) == 251);
        assert(((load >> 20) & 0x3fff) * 4 == 0x1c);
        assert(((load >> 34) & 31) == 3);
        assert(((load >> 16) & 15) == pred);
        assert((shl >> 48) == 0x5c48); // SHL register
        assert((shl & 255) == 7 && ((shl >> 8) & 255) == 251);
        assert(((shl >> 20) & 255) == 6);
        assert(((shl >> 16) & 15) == pred);
        assert(((shl >> 39) & 1) == wrap);
        // Evaluate Maxwell SHL as documented by integer_shift_left.cpp and
        // compare with the selected high word of the native zero-low funnel.
        for (u32 value : {0u, 1u, 0x80000001u, 0xffffffffu})
            for (u32 amount : {0u, 1u, 31u, 32u, 33u, 63u, 255u, 0xffffffffu}) {
                const u32 native_amount = wrap ? amount & 31 : amount > 32 ? 32 : amount;
                const u32 expected = native_amount == 32 ? 0 : value << native_amount;
                const u32 maxwell_amount = ((shl >> 39) & 1) ? amount & 31 : amount;
                const u32 actual = maxwell_amount >= 32 ? 0 : value << maxwell_amount;
                assert(actual == expected);
            }
    }
    auto i = shift(false, 7);
    i.words[0] &= ~(255u << 24); // nonzero low word requires a true funnel shift
    assert(!lower(i));
    i = shift(false, 7); i.words[2] |= 1u << 12; // right shift
    assert(!lower(i));
    i = shift(false, 7); i.words[1] |= 1u << 6; // misaligned cbuf address
    assert(!lower(i));
    i = shift(false, 7); i.words[1] |= 1u << 31; // source negate modifier
    assert(!lower(i));
}

static Instruction texture(u32 binding = 2, bool ms = true) {
    // TLD.SCR.LZ[.MS].NODEP RZ, R4, R6, R3, binding, 0xa, 2D, R.
    return {{0x06047b66, 0x30000a03u | (binding << 22),
             0x049e01ffu | (ms ? 0x4000u : 0), 0}};
}
static void texture_tests() {
    for (bool ms : {false, true}) {
        auto r = lower(texture(2, ms));
        require(r);
        assert(r.required_texture_buffer == 2);
        assert(r.instructions.size() == 2);
        const u64 w = r.instructions[0];
        assert((w >> 60) == 0xd); // TLDS
        assert(((w >> 53) & 15) == (ms ? 6u : 2u));
        assert((w & 255) == 4 && ((w >> 28) & 255) == 255);
        assert(((w >> 8) & 255) == 6 && ((w >> 20) & 255) == 3);
        assert(((w >> 36) & 0x1fff) == 0xa);
        assert(((w >> 49) & 1) == 1); // NODEP
    }
    // Descriptor conflict must retain x=R6, y=R7, sample=R3 and the new handle.
    const auto r = LowerToMaxwell(std::vector<Instruction>{texture(1, false), texture(2), exit_instruction()});
    require(r);
    assert(r.required_texture_buffer == 1);
    u32 copies[256]{};
    bool found = false;
    for (u64 w : r.instructions) {
        if ((w >> 48) == 0x5c98) copies[w & 255] = (w >> 20) & 255;
        if ((w >> 56) == 0xdd) {
            found = true;
            assert(((w >> 50) & 1) == 1); // TLD.B.MS
            assert(((w >> 28) & 7) == 2);
            assert(((w >> 8) & 255) == 250);
            assert(((w >> 20) & 255) == 253);
            assert(copies[250] == 6 && copies[251] == 7 && copies[254] == 3);
        }
    }
    assert(found);
    auto i = texture(); i.words[0] ^= 1u << 24; // odd coordinate pair
    assert(!lower(i));
    i = texture(); i.words[1] ^= 1u << 29; // MS with 1D shape
    assert(!lower(i));
    for (u32 bit : {12u, 13u, 15u}) { // AOFFI, clamp, half result stay unsupported
        i = texture(); i.words[2] |= 1u << bit; assert(!lower(i));
    }
}
int main() {
    atomic_tests();
    shift_tests();
    texture_tests();
    std::puts("Ampere MS texel fetch, displaced atomic, and cbuf shift tests passed");
}
