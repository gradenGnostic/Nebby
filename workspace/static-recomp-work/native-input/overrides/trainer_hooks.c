/* Moon EUR1.0 AOT hook boundaries. Optional native trainer implementation;
 * absent implementations preserve retail behavior, including other hosts. */
#include "overrides.h"
extern void nebby_trainer_before_exp(Context*) __attribute__((weak));
extern unsigned nebby_trainer_skip_position(Context*) __attribute__((weak));
unsigned nebby_trainer_override_version(void) { return 1; }
RECOMP_OVERRIDE(0x0031D6C4) {
    if(nebby_trainer_before_exp)nebby_trainer_before_exp(ctx);
    CALL(RECOMP_ORIGINAL(0x0031D6C4));
}
RECOMP_OVERRIDE(0x004170E4) {
    if(nebby_trainer_skip_position && nebby_trainer_skip_position(ctx)) {
        RETURN_TO(ctx->r[14]);
    }
    CALL(RECOMP_ORIGINAL(0x004170E4));
}
