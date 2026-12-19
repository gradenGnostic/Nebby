// SPDX-License-Identifier: GPL-3.0-or-later
// Hand-authored synthetic ISA only. Build with C++20 and the overlay Eglantine include path.
#include <array>
#include <cassert>
#include <cstdio>
#include <vector>
#include "shader_recompiler/frontend/ampere/lower_to_maxwell.h"
using Shader::Ampere::Instruction;
using Shader::Ampere::LowerToMaxwell;
static Instruction stop() { return {{0x794d, 0, 0x03800000, 0}}; }
static Instruction store(s32 offset, u32 predicate = 7, u32 base = 255, u32 data = 9, u32 type = 3) {
    return {{0x387U | (predicate << 12) | (base << 24),
             data | ((u32(offset) & 0xffffff) << 8), 0x00100000U | (type << 9), 0}};
}
static auto lower(Instruction i) { return LowerToMaxwell(std::vector<Instruction>{i, stop()}); }
static bool active(u32 predicate, bool p0) { return predicate == 7 || (p0 != bool(predicate & 8)); }
static Instruction load(s32 offset, u32 predicate = 7, u32 base = 255, u32 dest = 9) {
    return {{0x983U | (predicate << 12) | (dest << 16) | (base << 24),
             (u32(offset) & 0xffffff) << 8, 0x00300600U, 0}};
}
static void load_tests() {
    unsigned long cases = 0;
    for (s32 offset : {-8, -4, -2, 0, 2, 4, 6, 8})
        for (u32 predicate : {7U, 0U, 8U}) for (u32 base : {4U, 255U}) for (u32 dest : {9U, 255U}) {
            const auto p = lower(load(offset, predicate, base, dest));
            assert(p && p.instructions.size() == 2);
            const u64 w = p.instructions.front();
            assert((w >> 52) == 0xef4 && ((w >> 48) & 7) == 3); // LDL.S16
            assert(((w >> 44) & 3) == 1); // .LU (last use), not .CI/.CV/default
            assert((w & 255) == dest && ((w >> 8) & 255) == base);
            assert(((w >> 16) & 15) == predicate);
            const s32 displacement = static_cast<s32>(u32(w >> 20) << 8) >> 8;
            assert(displacement == offset);
            for (u32 value = 0; value < 65536; ++value) for (bool p0 : {false, true}) {
                std::array<u8, 32> memory{};
                for (u32 j = 0; j < memory.size(); ++j) memory[j] = (j * 37 + 0xa5) & 255;
                const s32 native_address = 12 + (base == 255 ? 0 : 4) + offset;
                memory[native_address] = value & 255;
                memory[native_address + 1] = value >> 8;
                const auto original = memory;
                const u32 sentinel = 0xa5c35a3c;
                u32 expected = sentinel, actual = sentinel;
                if (active(predicate, p0) && dest != 255)
                    expected = value | ((value & 0x8000) ? 0xffff0000U : 0);
                if (active((w >> 16) & 15, p0) && (w & 255) != 255) {
                    const s32 address = 12 + (((w >> 8) & 255) == 255 ? 0 : 4) + displacement;
                    const u32 raw = memory[address] | (u32{memory[address + 1]} << 8);
                    // Independent target S16 interpretation: subtract 2^16 for
                    // negative halfwords, then preserve that signed 32-bit value.
                    const s32 signed_value = (raw & 0x8000) ? s32(raw) - 65536 : s32(raw);
                    assert(((w >> 48) & 7) == 3);
                    actual = static_cast<u32>(signed_value);
                }
                assert(actual == expected && memory == original);
                ++cases;
            }
        }
    for (s32 offset : {-(1 << 23), (1 << 23) - 2}) assert(lower(load(offset)));
    for (s32 offset : {-3, -1, 1, 3, (1 << 23) - 1}) assert(!lower(load(offset)));
    for (u32 mode : {0x00100600U, 0x00500600U, 0x00700600U, 0x00300400U,
                     0x00300000U, 0x00300200U, 0x00300a00U, 0x00300c00U}) {
        auto i = load(0); i.words[2] = mode; assert(!lower(i));
    }
    auto i = load(0); i.words[1] |= 1U; assert(!lower(i)); // reserved source
    i = load(0); i.words[2] |= 1U << 27; assert(!lower(i)); // uniform address
    assert(!lower(load(0, 7, 252)) && !lower(load(0, 7, 255, 252))); // scratch aliases
    // A shared base/destination still reads the old address before writing it.
    i = load(2, 7, 9, 9);
    const auto p = lower(i);
    assert(p && ((p.instructions[0] >> 8) & 255) == 9 && (p.instructions[0] & 255) == 9);
    std::printf("Local LU.S16 load: %lu sign-extension/predicate cases plus cache, alignment and negative cases passed\n", cases);
}
int main() {
    unsigned long cases = 0;
    for (s32 offset : {-8, -4, -2, 0, 2, 4, 6, 8})
        for (u32 predicate : {7U, 0U, 8U}) for (u32 base : {4U, 255U}) for (u32 data : {9U, 255U}) {
            auto i = store(offset, predicate, base, data);
            const auto p = lower(i);
            assert(p && p.instructions.size() == 2);
            const u64 w = p.instructions.front();
            assert((w >> 52) == 0xef5 && ((w >> 48) & 7) == 3); // STL.S16
            assert((w & 255) == data && ((w >> 8) & 255) == base);
            assert(((w >> 16) & 15) == predicate);
            const s32 displacement = static_cast<s32>(u32(w >> 20) << 8) >> 8;
            assert(displacement == offset);
            for (u32 value = 0; value < 65536; ++value) for (bool p0 : {false, true}) {
                std::array<u8, 32> actual{}, expected{};
                for (u32 j = 0; j < actual.size(); ++j) actual[j] = expected[j] = (j * 37 + 0xa5) & 255;
                // RZ addresses zero; add an arena bias for signed offsets.
                const s32 native_base = base == 255 ? 0 : 4;
                const s32 native_address = 12 + native_base + offset;
                const u32 source = data == 255 ? 0 : value | 0xbeef0000U;
                if (active(predicate, p0)) {
                    expected[native_address] = source & 255;
                    expected[native_address + 1] = (source >> 8) & 255;
                }
                // Interpret the emitted STL's address/type/predicate/data fields.
                if (active((w >> 16) & 15, p0)) {
                    const s32 target_base = ((w >> 8) & 255) == 255 ? 0 : 4;
                    const s32 address = 12 + target_base + displacement;
                    const u32 target_data = (w & 255) == 255 ? 0 : value | 0xbeef0000U;
                    const u32 bytes = ((w >> 48) & 7) == 3 ? 2 : 4;
                    for (u32 j = 0; j < bytes; ++j) actual[address + j] = (target_data >> (8 * j)) & 255;
                }
                assert(actual == expected); // includes every untouched neighbour
                ++cases;
            }
        }
    for (s32 offset : {-(1 << 23), (1 << 23) - 2}) assert(lower(store(offset)));
    for (s32 offset : {-3, -1, 1, 3, (1 << 23) - 1}) assert(!lower(store(offset)));
    for (u32 type : {0U, 1U, 2U, 5U, 6U, 7U}) assert(!lower(store(0, 7, 255, 9, type)));
    auto i = store(0); i.words[0] |= 1U << 16; assert(!lower(i)); // reserved destination
    i = store(0); i.words[2] |= 1U << 27; assert(!lower(i)); // uniform address
    i = store(0); i.words[2] |= 1U << 21; assert(!lower(i)); // unknown cache mode
    assert(!lower(store(0, 7, 255, 252))); // reserved data register
    assert(!lower(store(0, 7, 252))); // reserved address register
    i = store(0); i.words[0] = (i.words[0] & ~0xfffU) | 0x983; i.words[1] = 0;
    assert(!lower(i)); // LDL.S16 without .LU remains unsupported
    // Existing scalar word stores/loads retain their type and alignment checks.
    assert(!lower(store(2, 7, 255, 9, 4)));
    for (s32 offset : {-4, 0, 4}) {
        const auto p = lower(store(offset, 7, 255, 9, 4));
        assert(p && ((p.instructions[0] >> 48) & 7) == 4);
        for (u32 mode : {0x00100800U, 0x00300800U}) {
            i = {{0xff097983U, (u32(offset) & 0xffffff) << 8, mode, 0}};
            const auto load = lower(i);
            assert(load && (load.instructions[0] >> 52) == 0xef4 && ((load.instructions[0] >> 48) & 7) == 4);
        }
    }
    std::printf("Local S16 store: %lu byte-preservation/predicate cases plus alignment and negative cases passed\n", cases);
    load_tests();
}
