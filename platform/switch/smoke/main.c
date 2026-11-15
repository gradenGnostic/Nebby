/* Smallest libnx startup isolation test. No renderer and no game content. */
#include <switch.h>
#include <string.h>

u32 __nx_heap_size = 16u * 1024u * 1024u;

int main(void) {
    const char *start = "NEBBY_LIBNX_SMOKE main entered; no graphics/game code\n";
    svcOutputDebugString(start, strlen(start));
    for (unsigned i = 0; i < 100 && appletMainLoop(); ++i)
        svcSleepThread(10000000);
    const char *end = "NEBBY_LIBNX_SMOKE normal return\n";
    svcOutputDebugString(end, strlen(end));
    return 0;
}
