/* Shared GFL buffer synchronization; no shelved UI code is included. */
#include <string.h>
#include "native_vector_sync.c"
void pc_input_reset_vectors(void) {
    memset(devices,0,sizeof(devices));memset(pending,0,sizeof(pending));
    device_count=pending_count=0;
}
