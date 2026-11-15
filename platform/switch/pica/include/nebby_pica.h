// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef NEBBY_SWITCH_PICA_H
#define NEBBY_SWITCH_PICA_H
#include <stdint.h>
#include "nebby_pica_draw.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef struct nebby_pica_backend nebby_pica_backend;
typedef void (*nebby_pica_acquire_hook)(int after);
enum nebby_pica_status {
    NEBBY_PICA_OK = 0,
    NEBBY_PICA_INVALID_ARGUMENT = 1,
    NEBBY_PICA_UNSUPPORTED_PRESENTATION = 2,
    NEBBY_PICA_BACKEND_ERROR = 3,
    NEBBY_PICA_NOT_INITIALIZED = 4,
    NEBBY_PICA_UNSUPPORTED_DRAW = 5,
    NEBBY_PICA_DRAW_SKIPPED = 6
};

// Explicit POD translation of the current Moon transfer facade. Do not pass a
// Fast::PicaDisplayTransferView (the fork has a different C++ layout).
// PresentationMode: 0 Replace, 1 AlphaOverlay. Moon's custom region/aspect and
// opacity override have no equivalent in this donor and are explicitly rejected.
typedef struct nebby_pica_fill_v1 {
    uint32_t struct_size;
    uint32_t abi_version;
    uint64_t render_target_namespace;
    uint32_t start_physical_address;
    uint32_t end_physical_address;
    uint32_t value;
    uint16_t control;
} nebby_pica_fill_v1;

typedef struct nebby_pica_transfer_v1 {
    uint32_t struct_size;
    uint32_t abi_version; // 1
    uint64_t completion_id;
    uint64_t render_target_namespace;
    uint64_t after_draw_submission_id;
    uint32_t input_physical_address;
    uint32_t output_physical_address;
    uint32_t flags;
    uint32_t texture_copy_bytes;
    uint16_t input_width, input_height, output_width, output_height;
    uint8_t present, presentation_mode, has_presentation_region, presentation_opaque;
    float presentation_region[4]; // x,y,width,height; ignored when absent
    float presentation_aspect;
} nebby_pica_transfer_v1;

// Pure validation/conversion: no device, guest writes or submissions.
int nebby_pica_validate_transfer(const nebby_pica_transfer_v1* transfer);
// Construction and destruction do not initialize a GPU device.
nebby_pica_backend* nebby_pica_create(void);
void nebby_pica_destroy(nebby_pica_backend* backend);
const char* nebby_pica_name(nebby_pica_backend* backend);
const char* nebby_pica_last_error(nebby_pica_backend* backend);
int nebby_pica_initialize(nebby_pica_backend* backend);
int nebby_pica_submit_transfer(nebby_pica_backend* backend, const nebby_pica_transfer_v1* transfer);
// Diagnostics are NUL terminated when error_capacity > 0. No GPU calls.
int nebby_pica_validate_draw(const nebby_pica_draw_v1* draw, char* error, uint64_t error_capacity);
// Borrows all spans through this synchronous call only. OK means accepted by
// donor API, not GPU completion. DRAW_SKIPPED reports donor skipped-draw stats.
int nebby_pica_submit_draw(nebby_pica_backend* backend, const nebby_pica_draw_v1* draw);
// Frame lifecycle for backends that defer presentation to EndFrame.
int nebby_pica_begin_frame(nebby_pica_backend* backend);
int nebby_pica_has_active_frame(nebby_pica_backend* backend);
int nebby_pica_end_frame(nebby_pica_backend* backend);
int nebby_pica_finish_render(nebby_pica_backend* backend);
int nebby_pica_submit_fill(nebby_pica_backend* backend, const nebby_pica_fill_v1* fill);
// Set before initializing/submitting; this API is render-thread confined.
void nebby_pica_set_acquire_hook(nebby_pica_acquire_hook hook);
nebby_pica_acquire_hook nebby_pica_get_acquire_hook(void);
int nebby_pica_oot_grass_enabled(void); // always 0 in this build

#ifdef __cplusplus
}
#endif
#endif
