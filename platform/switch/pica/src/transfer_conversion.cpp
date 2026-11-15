// SPDX-License-Identifier: GPL-3.0-or-later
#include "transfer_conversion.h"

namespace Nebby::SwitchPica {
int ConvertTransfer(const nebby_pica_transfer_v1* input,
                    Fast::Renderer3ds::PicaDisplayTransferView& output) {
    if (!input || input->struct_size != sizeof(*input) || input->abi_version != 1 ||
        input->present > 1 || input->has_presentation_region > 1 || input->presentation_opaque > 1)
        return NEBBY_PICA_INVALID_ARGUMENT;
    if (input->has_presentation_region || input->presentation_opaque || input->presentation_aspect != 0.0f)
        return NEBBY_PICA_UNSUPPORTED_PRESENTATION;
    Fast::Renderer3ds::PicaPresentationMode mode;
    switch (input->presentation_mode) {
        case 0: mode = Fast::Renderer3ds::PicaPresentationMode::Replace; break;
        case 1: mode = Fast::Renderer3ds::PicaPresentationMode::AlphaOverlay; break;
        default: return NEBBY_PICA_UNSUPPORTED_PRESENTATION;
    }
    Fast::Renderer3ds::PicaDisplayTransferView value{};
    value.CompletionId = input->completion_id;
    value.RenderTargetNamespace = input->render_target_namespace;
    value.AfterDrawSubmissionId = input->after_draw_submission_id;
    value.InputPhysicalAddress = input->input_physical_address;
    value.OutputPhysicalAddress = input->output_physical_address;
    value.Flags = input->flags;
    value.TextureCopyBytes = input->texture_copy_bytes;
    value.InputWidth = input->input_width;
    value.InputHeight = input->input_height;
    value.OutputWidth = input->output_width;
    value.OutputHeight = input->output_height;
    value.Present = input->present != 0;
    value.PresentationMode = mode;
    // Current Moon facade has no guest-materialization/line-offset fields.
    // Preserve the donor's explicit defaults instead of inferring ownership.
    value.MaterializeGuest = false;
    value.InputLineOffset = 0;
    output = value;
    return NEBBY_PICA_OK;
}
}

extern "C" int nebby_pica_validate_transfer(const nebby_pica_transfer_v1* input) {
    Fast::Renderer3ds::PicaDisplayTransferView value;
    return Nebby::SwitchPica::ConvertTransfer(input, value);
}
