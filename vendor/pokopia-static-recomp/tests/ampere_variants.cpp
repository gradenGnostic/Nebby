// Focused checks for native encodings observed in Pokopia shader captures.
#include <cassert>
#include <cstdio>
#include "shader_recompiler/frontend/ampere/lower_to_maxwell.h"

using namespace Shader::Ampere;
static LoweredProgram lower(Instruction instruction) {
    const std::array code{instruction, Instruction{{0x794d, 0, 0x03800000, 0}}};
    return LowerToMaxwell(code, "full");
}
int main() {
    // UR22 starts the second uniform bank at R240; URZ reads RZ.
    for (unsigned ur : {0U, 15U, 16U, 21U, 22U, 27U, 63U}) {
        const auto r = lower({{0x00147c02, ur, 0x08000f00, 0x000fc800}});
        assert(r && r.instructions.size() == 2);
        const unsigned expected = ur < 22 ? 216 + ur : ur < 28 ? 218 + ur : 255;
        assert(((r.instructions[0] >> 20) & 255) == expected);
        assert((r.instructions[0] & 255) == 20);
    }
    for (unsigned ur : {28U, 62U, 64U, 256U})
        assert(!lower({{0x00147c02, ur, 0x08000f00, 0}}));
    // Both scalar load cache policies address the same private per-thread word.
    const auto a = lower({{0xff197983, 0x400, 0x00100800, 0x000ea200}});
    const auto b = lower({{0xff197983, 0x400, 0x00300800, 0x000ea200}});
    assert(a && b && a.instructions == b.instructions);
    assert(((a.instructions[0] >> 20) & 0xffffff) == 4);
    assert((a.instructions[0] & 255) == 25);
    assert(((a.instructions[0] >> 8) & 255) == 255);
    assert(!lower({{0xff197983, 0x100, 0x00100800, 0}})); // misaligned
    assert(!lower({{0xff197983, 0, 0x00500800, 0}})); // unsupported policy
    // Predication survives lowering, including an inverted predicate.
    const auto p = lower({{0xff19a983, 0, 0x00100800, 0}});
    assert(p && ((p.instructions[0] >> 16) & 15) == 10);
    const auto low = lower({{0x00017305, 7, 0x0010f000, 0}});
    const auto high = lower({{0x00017305, 0x10000007, 0x0010f000, 0}});
    assert(low && high && low.instructions.size() == high.instructions.size());
    assert((low.instructions[0] ^ high.instructions[0]) == (1ULL << 41));
    assert(((high.instructions[0] >> 20) & 255) == 7);
    assert(std::equal(low.instructions.begin() + 1, low.instructions.end(), high.instructions.begin() + 1));
    assert(!lower({{0x00017305, 0x20000007, 0x0010f000, 0}}));
    assert(!lower({{0x00017305, 0x10000007, 0x00203000, 0}}));
    // Captured @UP1 USHF.R.U32.HI UR9, URZ, 2, UR14. Preserve guest P5
    // around loading UP1 and predicate the shift on the mapped uniform predicate.
    const auto ushf = lower({{0x3f091899, 2, 0x0801160e, 0x000fe400}});
    assert(ushf && ushf.instructions.size() == 5);
    const auto shift = ushf.instructions[2];
    assert((shift & 255) == 225 && ((shift >> 8) & 255) == 230);
    assert(((shift >> 16) & 15) == 5 && ((shift >> 20) & 0x7ffff) == 2);
    const auto bank2 = lower({{0x3f097899, 2, 0x08011617, 0}});
    assert(bank2 && ((bank2.instructions[0] >> 8) & 255) == 241);
    assert(!lower({{0x3f097899, 2, 0x0801161c, 0}})); // unmapped UR28
    assert(!lower({{0x3f097899, 33, 0x0801160e, 0}})); // unsupported amount
    const auto txq = lower({{0x03047b6f, 0x1800, 0x00000703, 0x000f4200}});
    assert(txq && txq.instructions.size() == 5 && txq.required_texture_buffer == 0);
    assert((txq.instructions[1] & 255) == 4 && (txq.instructions[2] & 255) == 5 &&
           (txq.instructions[3] & 255) == 3);
    assert(((txq.instructions[3] >> 20) & 255) == 252);
    assert(!lower({{0x03057b6f, 0x1800, 0x00000703, 0}})); // unaligned first pair
    assert(!lower({{0x03047b6f, 0x1800, 0x000007ff, 0}})); // missing third destination
    std::puts("Ampere MOV, local load, F16 conversion, guarded USHF and split TXQ: passed");
}
