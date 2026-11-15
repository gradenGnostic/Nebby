// SPDX-License-Identifier: GPL-3.0-or-later
// C frontend linkage/constructor reference. Does not initialize or draw on GPU.
#include "nebby_pica.h"
#include <string.h>
static void acquire_hook(int after) { (void)after; }
int main(void) {
    nebby_pica_set_acquire_hook(acquire_hook);
    if (nebby_pica_get_acquire_hook() != acquire_hook || nebby_pica_oot_grass_enabled()) return 1;
    nebby_pica_backend* backend = nebby_pica_create();
    if (!backend) return 2;
    int result = strcmp(nebby_pica_name(backend), "deko3d") != 0 ? 3 : 0;
    nebby_pica_transfer_v1 transfer = {0};
    transfer.struct_size = sizeof(transfer);
    transfer.abi_version = 1;
    if (nebby_pica_validate_transfer(&transfer) != NEBBY_PICA_OK) result = 4;
    if (nebby_pica_submit_transfer(backend, &transfer) != NEBBY_PICA_NOT_INITIALIZED) result = 5;
    // Exercise the callable draw entry's validation, never device initialization.
    if (nebby_pica_submit_draw(backend, 0) != NEBBY_PICA_INVALID_ARGUMENT) result = 6;
    nebby_pica_destroy(backend);
    nebby_pica_set_acquire_hook(0);
    return result;
}
