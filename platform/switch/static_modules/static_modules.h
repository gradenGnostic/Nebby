/* Static module registry for the existing runtime's C-ABI service boundaries.
 * This is not a Horizon dynamic loader. Register linked implementations only. */
#ifndef NEBBY_STATIC_MODULES_H
#define NEBBY_STATIC_MODULES_H
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif
typedef struct {
    const char *name;
    void *address;
} NebbyStaticSymbol;

/* Configure once on the startup thread, before exposing handles to workers.
 * Names and symbol arrays must remain alive for the application's lifetime. */
int nebby_static_module_register(const char *name, const NebbyStaticSymbol *symbols, size_t count);
void nebby_static_modules_freeze(void);
void *nebby_static_module_open(const char *name, int flags);
void *nebby_static_module_symbol(void *handle, const char *name);
int nebby_static_module_close(void *handle);
const char *nebby_static_module_error(void);
#ifdef __cplusplus
}
#endif
#endif
