/* SPDX-License-Identifier: MIT OR Apache-2.0 */
#include <switch.h>
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

u32 __nx_heap_size = 0u;
extern int nebby_rust_std_probe(void);

void nebby_probe_log(const char *message, size_t length) {
    svcOutputDebugString(message, length);
}

/* std's Horizon entropy backend calls getrandom. Use libnx's actual random
 * implementation; unsupported flags fail rather than fabricate entropy. */
ssize_t getrandom(void *buffer, size_t length, unsigned flags) {
    if ((flags & ~3u) || length > SSIZE_MAX) { errno = EINVAL; return -1; }
    randomGet(buffer, length);
    return (ssize_t)length;
}

/* Newlib does not provide sysconf. Only the requests backed by this fixed
 * platform are implemented; every other request fails explicitly. */
long sysconf(int name) {
    switch (name) {
        case _SC_PAGESIZE: return 4096;
        default: errno = EINVAL; return -1;
    }
}

int main(void) {
    const char *begin = "NEBBY_RUST_STD_PROBE libnx main entered\n";
    nebby_probe_log(begin, strlen(begin));
    /* libnx startup mounts sdmc; the Rust write checks its availability. */
    int result = nebby_rust_std_probe();
    char message[96];
    int length = snprintf(message, sizeof(message), "NEBBY_RUST_STD_PROBE C result=%d\n", result);
    nebby_probe_log(message, (size_t)length);
    for (unsigned i = 0; i < 100 && appletMainLoop(); ++i) svcSleepThread(10000000);
    return result;
}
