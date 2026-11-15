// SPDX-License-Identifier: GPL-3.0-or-later
// Host-side semantic boundary test: real fork headers, no GPU or game assets.
#include "transfer_conversion.h"
#include <cassert>
#include <cstdio>
#include <limits>
#include <type_traits>

namespace Fast {
using WindowAcquireHook = void (*)(bool);
void SetWindowAcquireHook(WindowAcquireHook);
WindowAcquireHook GetWindowAcquireHook();
}
namespace {
int hook_events = 0;
void Hook(bool after) { hook_events = hook_events * 10 + (after ? 2 : 1); }
}
int main() {
    static_assert(std::is_standard_layout_v<nebby_pica_transfer_v1>);
    static_assert(std::is_trivially_copyable_v<nebby_pica_transfer_v1>);
    nebby_pica_transfer_v1 input{};
    input.struct_size = sizeof(input);
    input.abi_version = 1;
    input.completion_id = 0x123456789abcdef0ULL;
    input.render_target_namespace = 0x2233445566778899ULL;
    input.after_draw_submission_id = 0xfedcba9876543210ULL;
    input.input_physical_address = 0x18000000;
    input.output_physical_address = 0x18400000;
    input.input_width = 480; input.input_height = 400;
    input.output_width = 240; input.output_height = 200;
    input.flags = 0x10203040;
    input.texture_copy_bytes = 0x1234;
    input.present = 1;
    input.presentation_mode = 1;
    Fast::Renderer3ds::PicaDisplayTransferView output;
    assert(Nebby::SwitchPica::ConvertTransfer(&input, output) == NEBBY_PICA_OK);
    assert(output.CompletionId == input.completion_id);
    assert(output.RenderTargetNamespace == input.render_target_namespace);
    assert(output.AfterDrawSubmissionId == input.after_draw_submission_id);
    assert(output.InputPhysicalAddress == 0x18000000 && output.OutputPhysicalAddress == 0x18400000);
    assert(output.InputWidth == 480 && output.InputHeight == 400);
    assert(output.OutputWidth == 240 && output.OutputHeight == 200);
    assert(output.Flags == 0x10203040 && output.TextureCopyBytes == 0x1234);
    assert(output.Present && output.PresentationMode == Fast::Renderer3ds::PicaPresentationMode::AlphaOverlay);
    assert(!output.MaterializeGuest && output.InputLineOffset == 0);
    input.present = 0; input.presentation_mode = 0;
    assert(Nebby::SwitchPica::ConvertTransfer(&input, output) == NEBBY_PICA_OK);
    assert(!output.Present && output.PresentationMode == Fast::Renderer3ds::PicaPresentationMode::Replace);

    // Unsupported Moon presentation must fail explicitly and leave output intact.
    input.completion_id = 42;
    const auto unchanged = output.CompletionId;
    input.has_presentation_region = 1;
    assert(Nebby::SwitchPica::ConvertTransfer(&input, output) == NEBBY_PICA_UNSUPPORTED_PRESENTATION);
    assert(output.CompletionId == unchanged);
    input.has_presentation_region = 0; input.presentation_aspect = 16.f / 9.f;
    assert(nebby_pica_validate_transfer(&input) == NEBBY_PICA_UNSUPPORTED_PRESENTATION);
    input.presentation_aspect = std::numeric_limits<float>::quiet_NaN();
    assert(nebby_pica_validate_transfer(&input) == NEBBY_PICA_UNSUPPORTED_PRESENTATION);
    input.presentation_aspect = 0; input.presentation_opaque = 1;
    assert(nebby_pica_validate_transfer(&input) == NEBBY_PICA_UNSUPPORTED_PRESENTATION);
    input.presentation_opaque = 0; input.presentation_mode = 2;
    assert(nebby_pica_validate_transfer(&input) == NEBBY_PICA_UNSUPPORTED_PRESENTATION);
    input.presentation_mode = 0; input.present = 2;
    assert(nebby_pica_validate_transfer(&input) == NEBBY_PICA_INVALID_ARGUMENT);
    input.present = 0; input.struct_size--;
    assert(nebby_pica_validate_transfer(&input) == NEBBY_PICA_INVALID_ARGUMENT);
    input.struct_size++; input.abi_version = 2;
    assert(nebby_pica_validate_transfer(&input) == NEBBY_PICA_INVALID_ARGUMENT);
    assert(nebby_pica_validate_transfer(nullptr) == NEBBY_PICA_INVALID_ARGUMENT);

    assert(Fast::GetWindowAcquireHook() == nullptr);
    Fast::SetWindowAcquireHook(Hook);
    assert(Fast::GetWindowAcquireHook() == Hook);
    Fast::GetWindowAcquireHook()(false);
    Fast::GetWindowAcquireHook()(true);
    assert(hook_events == 12);
    Fast::SetWindowAcquireHook(nullptr);
    assert(Fast::GetWindowAcquireHook() == nullptr);
    std::puts("pica host boundary: transfer conversion/rejections and real acquire-hook storage passed");
}
