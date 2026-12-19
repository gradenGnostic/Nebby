#!/usr/bin/env python3
"""Apply verified shader repairs to an Eden-based Intel runtime overlay.

This operates on code only, never generated guest C or save data. It follows
Eden-NS2's existing lowering. SM87/SM52/SM60 nvdisasm and synthetic ISA tests verify
FP16 lane selection, 2D multisample fetch packing, atomic byte displacements,
zero-low-word constant-buffer shifts, CALL entry into validated return linkage,
packed HFMA addend absolute value, and aligned local signed-halfword spills.
Unsupported modes remain rejected.
"""
import argparse
from pathlib import Path


REPLACEMENTS = [
        (
            '            if ((!half && !small && !word && !byte && !short_word) || (opcode != 0xb05 && (insn.words[1] & 0xffffff00U))) {',
            '            // Scalar F16 conversion uses bit 60 for .H1 (not the packed-half ALU swizzle).\n'
            '            // Only selectors 0/1 are defined; keep modifiers and reserved bits rejected.\n'
            '            const u32 source_mask = half ? 0x100000ffU : 0xffU;\n'
            '            if ((!half && !small && !word && !byte && !short_word) ||\n'
            '                (opcode != 0xb05 && (insn.words[1] & ~source_mask))) {',
        ),
        ('extract_half({source, 2, false, false}, 0, 252);',
         'extract_half({source, insn.Bits(60, 1) ? 3U : 2U, false, false}, 0, 252);'),
        ('op != 0x210 && op != 0x810 && op != 0x311 && op != 0x312 &&',
         'op != 0x210 && op != 0x810 && op != 0x305 && op != 0x311 && op != 0x312 &&'),
        # Match the entire register-address ATOM body so the uniform-pointer
        # variant cannot accidentally be changed. Keep its existing ADD U32,
        # STRONG.GPU, PT-output restrictions; only widen the displacement form.
        (
            '''            // uniform-register addressing (bit 91). Only a zero offset and the captured ADD U32 form pass.
            const u32 address = insn.Bits(24, 8), data = insn.Bits(32, 8);
            if (address >= 254 || (address & 1) || data == 255 || insn.Bits(40, 24) ||
                insn.words[2] != 0x001ee100)
                return fail(index, "native global register atomic mode");
            emit(0xed00000000000000ULL | predicate | dest | (u64{address} << 8) |
                (u64{data} << 20) | (u64{1} << 48));''',
            '''            // uniform-register addressing (bit 91). Maxwell's signed byte offset is 20 bits.
            const u32 address = insn.Bits(24, 8), data = insn.Bits(32, 8);
            const s32 offset = static_cast<s32>(insn.Bits(40, 24) << 8) >> 8;
            if (address >= 254 || (address & 1) || data == 255 || offset < -(1 << 19) || offset >= (1 << 19) ||
                insn.words[2] != 0x001ee100)
                return fail(index, "native global register atomic mode");
            emit(0xed00000000000000ULL | predicate | dest | (u64{address} << 8) |
                (u64{data} << 20) | (u64{static_cast<u32>(offset) & 0xfffffU} << 28) | (u64{1} << 48));''',
        ),
        # MS is only accepted for SCR 2D.LZ: x/y in the aligned A pair,
        # sample index in B. AOFFI/CL/F16 and other shapes stay unsupported.
        (
            '''        case 0xb66: { // TLD.SCR.LZ, direct texel fetch
            const u32 mask = insn.Bits(72, 4);
            const u32 dimension = insn.Bits(61, 3);''',
            '''        case 0xb66: { // TLD.SCR.LZ, direct texel fetch
            const u32 mask = insn.Bits(72, 4);
            const u32 dimension = insn.Bits(61, 3);
            const bool multisample = insn.Bits(78, 1) != 0;''',
        ),
        (
            '''                swizzle == ~0U || insn.Bits(76, 5) ||
                insn.Bits(81, 3) != 7 || insn.Bits(87, 3) != 1 ||''',
            '''                swizzle == ~0U || (insn.words[2] & 0x0001b000U) ||
                (multisample && (dimension != 1 || (source_a & 1) || source_a >= 254)) ||
                insn.Bits(81, 3) != 7 || insn.Bits(87, 3) != 1 ||''',
        ),
        (
            '''                copy(250, source_a);
                if (array || volume) copy(251, source_a + 1);
                if (dimension != 0) copy(array || volume ? 252 : 251, source_b);''',
            '''                copy(250, source_a);
                // SCR 2D.MS packs x/y in source_a and the sample index in source_b.
                // Bindless TLD reads the handle at R253, then the sample at R254.
                if (array || volume || multisample) copy(251, source_a + 1);
                if (multisample) copy(254, source_b);
                else if (dimension != 0) copy(array || volume ? 252 : 251, source_b);''',
        ),
        (
            '''                     (u64{253} << 20) | (u64{array ? 3U : volume ? 4U : dimension == 0 ? 0U : 2U} << 28) |
                     (u64{mask} << 31) | (u64{7} << 51) | (u64{insn.Bits(90, 1)} << 49));''',
            '''                     (u64{253} << 20) | (u64{array ? 3U : volume ? 4U : dimension == 0 ? 0U : 2U} << 28) |
                     (u64{mask} << 31) | (u64{7} << 51) | (u64{multisample} << 50) |
                     (u64{insn.Bits(90, 1)} << 49));''',
        ),
        (
            '''                 (u64{swizzle} << 50) | (u64{array ? 8U : volume ? 7U : dimension == 0 ? 0U : 2U} << 53));''',
            '''                 (u64{swizzle} << 50) | (u64{multisample ? 6U : array ? 8U : volume ? 7U : dimension == 0 ? 0U : 2U} << 53));''',
        ),
        # A general nonzero-low-word SHF would require true funnel semantics.
        # Restrict this new form to zero-low U32 left/high, including .W.
        (
            '        case 0x419: { // SHF.L.U32.HI with zero low word and immediate high word.',
            '''        case 0x619: { // SHF.L.U32.HI with zero low word and a constant-buffer high word.
            if (insn.Bits(24, 8) != 255 || (insn.words[2] & ~0x8ffU) != 0x00010600 ||
                insn.Bits(62, 2) || !valid_cbuf())
                return fail(index, "native constant-word left shift mode");
            const u32 high = materialize(2, 0, 251, false, false);
            emit(base(0x5c48000000000000ULL) | (u64{high} << 8) |
                 (u64{insn.Bits(64, 8)} << 20) | (u64{insn.Bits(75, 1)} << 39));
            break;
        }
        case 0x419: { // SHF.L.U32.HI with zero low word and immediate high word.''',
        ),
        # A CALL to the validated entry executes the upper-link initialization,
        # even when that entry is immediately before RET. Other bypasses fail.
        (
            '''                    (relocation.target == index - 1 && (!inplace_link ||
                     relocation.output_index < result.source_instruction_offsets[active_entry])))''',
            '''                    (relocation.target == index - 1 && (!inplace_link ||
                     (relocation.output_index < result.source_instruction_offsets[active_entry] &&
                      !(relocation.call && relocation.target == active_entry)))))''',
        ),
        # Only the immediate-multiplier form gains packed C abs. R252 is its
        # unused C scratch slot; keep F32 swizzles and other forms fail-closed.
        (
            '''            const auto c = half_source(2);
            if (insn.Bits(86, 1)) { // H0_NH1: negate only the upper packed component.''',
            '''            auto c = half_source(2);
            if (insn.Bits(86, 1)) { // H0_NH1: negate only the upper packed component.''',
        ),
        (
            '''            if (b.absolute || c.absolute || (a.absolute && a.reg >= 248))
                return fail(index, "native half fused multiply-add absolute source");''',
            '''            if (b.absolute || (c.absolute && (opcode != 0x831 || c.swizzle == 1 ||
                                            (c.reg >= reserved_register && c.reg != 255))) ||
                (a.absolute && a.reg >= 248))
                return fail(index, "native half fused multiply-add absolute source");
            if (c.absolute) {
                // Packed abs precedes the unchanged swizzle and C negation.
                // A and B use R250/R251, leaving R252 free for this register C.
                emit(0x0400000000000000ULL | predicate | 252 | (u64{c.reg} << 8) |
                     (u64{0x7fff7fffU} << 20));
                c.reg = 252;
                c.absolute = false;
            }''',
        ),
        # Preserve exact existing LDL/STL.32 modes; only add naturally aligned
        # STL.S16 and LDL.LU.S16. Keep the load's last-use cache hint explicitly.
        (
            '''        case 0x387: case 0x983: { // Scalar local spills with register-relative byte offsets.
            const bool store = opcode == 0x387;
            const u32 data = store ? insn.Bits(32, 8) : static_cast<u32>(dest);
            if ((store && insn.Bits(16, 8)) || (!store && insn.Bits(32, 8)) ||
                (data >= reserved_register && data != 255) ||
                (insn.Bits(40, 24) & 3) ||
                (insn.words[2] != 0x00100800U && (store || insn.words[2] != 0x00300800U)))
                return fail(index, "native local scalar spill mode");
            emit((store ? 0xef50000000000000ULL : 0xef40000000000000ULL) | predicate |
                 data | (u64{insn.Bits(24, 8)} << 8) | (u64{insn.Bits(40, 24)} << 20) | (u64{4} << 48));''',
            '''        case 0x387: case 0x983: { // Scalar local spills with register-relative byte offsets.
            const bool store = opcode == 0x387;
            const bool short_store = store && insn.words[2] == 0x00100600U;
            const bool short_load = !store && insn.words[2] == 0x00300600U;
            const bool short_access = short_store || short_load;
            const u32 data = store ? insn.Bits(32, 8) : static_cast<u32>(dest);
            if ((store && insn.Bits(16, 8)) || (!store && insn.Bits(32, 8)) ||
                (data >= reserved_register && data != 255) ||
                (insn.Bits(40, 24) & (short_access ? 1U : 3U)) ||
                (!short_access && insn.words[2] != 0x00100800U && (store || insn.words[2] != 0x00300800U)))
                return fail(index, "native local scalar spill mode");
            emit((store ? 0xef50000000000000ULL : 0xef40000000000000ULL) | predicate |
                 data | (u64{insn.Bits(24, 8)} << 8) | (u64{insn.Bits(40, 24)} << 20) |
                 // LDL.LU is a last-use cache hint, not a different memory value.
                 // Preserve it in Maxwell's cache field; S16 sign-extends to 32 bits.
                 (u64{short_load} << 44) | (u64{short_access ? 3U : 4U} << 48));''',
        ),
]


def apply(runtime: Path) -> None:
    path = runtime / 'third_party/eglantine/shader_recompiler/frontend/ampere/lower_to_maxwell.h'
    original = path.read_text()
    text = original
    for old, new in REPLACEMENTS:
        # The new block can contain the old insertion anchor. Remove that one
        # block before checking for stale/duplicate old text elsewhere.
        if text.count(new) == 1 and old not in text.replace(new, '', 1):
            continue
        if text.count(new) != 0 or text.count(old) != 1:
            raise ValueError(f'Overlay needs review: {old[:80]}')
        text = text.replace(old, new, 1)
    # Validate every replacement before writing, including on partially patched
    # inputs. Any upstream drift or ambiguity leaves the original file intact.
    if text != original:
        path.write_text(text)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('runtime', type=Path)
    apply(parser.parse_args().runtime)
