/* Reuse the verified native override; reset its host registrations per session. */
#include "native_input.c"
void pc_input_reset_devices(void) {
    memset(buttons,0,sizeof(buttons));memset(vectors,0,sizeof(vectors));
    button_count=0;vector_count[0]=vector_count[1]=0;
}
