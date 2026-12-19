// SPDX-License-Identifier: GPL-3.0-or-later
// Hand-authored synthetic ISA cases. Build with C++20 and the overlay's Eglantine include path.
#include <cassert>
#include <cstdio>
#include <vector>
#include "shader_recompiler/frontend/ampere/lower_to_maxwell.h"
using Shader::Ampere::Instruction;
using Shader::Ampere::LowerToMaxwell;

static Instruction move(u32 reg, u32 value) {
    return {{0x7802U | (reg << 16), value, 0xf00, 0}};
}
static Instruction transfer(u32 opcode, u32 at, u32 target, u32 reg = 0) {
    const s64 relative = (s64{target} - at - 1) * 16;
    const u32 mode = opcode == 0x7947 || opcode == 0x8947 ? 0x03800000U : 0x03c00000U;
    return {{opcode | (reg << 24), static_cast<u32>(relative),
             mode | static_cast<u32>((static_cast<u64>(relative) >> 32) & 0x3ffff), 0}};
}
static Instruction ret(u32 at, u32 reg) { return transfer(0x7950, at, 0, reg); }
static Instruction stop() { return {{0x794d, 0, 0x03800000, 0}}; }
static void check(const char* name, const std::vector<Instruction>& code, bool expected) {
    const auto result = LowerToMaxwell(code);
    if (bool(result) != expected) {
        std::fprintf(stderr, "%s: unexpected %s at %#x: %.*s\n", name,
                     result ? "acceptance" : "rejection", result.error_offset,
                     int(result.error.size()), result.error.data());
    }
    assert(bool(result) == expected);
    if (expected) assert(result.instructions.back() == 0xe32000000007000fULL);
}
int main() {
    // The entry initializes only the upper word; the lower link remains in R42.
    check("two-instruction callee",
          {move(42, 32), transfer(0x7944, 1, 3), stop(), move(43, 0), ret(4, 42)}, true);
    check("multiple callers",
          {move(42, 32), transfer(0x7944, 1, 5), move(42, 64), transfer(0x7944, 3, 5),
           stop(), move(43, 0), ret(6, 42)}, true);
    check("call directly to RET bypassing upper zero",
          {move(42, 32), transfer(0x7944, 1, 4), stop(), move(43, 0), ret(4, 42)}, false);
    check("external branch bypasses upper zero",
          {transfer(0x8947, 0, 6), move(42, 48), transfer(0x7944, 2, 4), stop(),
           move(0, 1), move(43, 0), ret(6, 42)}, false);
    check("nonzero upper word",
          {move(42, 32), transfer(0x7944, 1, 3), stop(), move(43, 1), ret(4, 42)}, false);
    check("overwritten lower link",
          {move(42, 32), transfer(0x7944, 1, 3), stop(), move(42, 0), move(43, 0), ret(5, 42)}, false);
    std::puts("Synthetic return-linkage regression tests passed");
}
