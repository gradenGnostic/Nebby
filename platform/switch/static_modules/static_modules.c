#include "static_modules.h"
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

typedef struct {
    const char *name;
    const NebbyStaticSymbol *symbols;
    size_t count;
} Module;
static Module modules[8];
static size_t module_count;
static bool frozen;
static _Thread_local const char *error_text;

static int fail(const char *error) { error_text = error; return -1; }
static const char *base_name(const char *path) {
    const char *name = path;
    for (; *path; ++path) if (*path == '/' || *path == '\\') name = path + 1;
    return name;
}
static Module *valid_handle(void *handle) {
    for (size_t i = 0; i < module_count; ++i)
        if (handle == &modules[i]) return &modules[i];
    return NULL;
}
int nebby_static_module_register(const char *name, const NebbyStaticSymbol *symbols, size_t count) {
    if (frozen) return fail("Static module configuration is frozen");
    if (!name || !*name || strcmp(name, base_name(name)) || !symbols || !count)
        return fail("Invalid static module declaration");
    if (module_count == sizeof(modules) / sizeof(modules[0])) return fail("Static module capacity exceeded");
    for (size_t i = 0; i < module_count; ++i)
        if (!strcmp(modules[i].name, name)) return fail("Duplicate static module name");
    for (size_t i = 0; i < count; ++i) {
        if (!symbols[i].name || !*symbols[i].name || !symbols[i].address)
            return fail("Invalid static symbol declaration");
        for (size_t j = 0; j < i; ++j)
            if (!strcmp(symbols[i].name, symbols[j].name)) return fail("Duplicate static symbol name");
    }
    modules[module_count++] = (Module){ name, symbols, count };
    return 0;
}
void nebby_static_modules_freeze(void) { frozen = true; }
void *nebby_static_module_open(const char *path, int flags) {
    if (!frozen) { fail("Freeze static module configuration before opening modules"); return NULL; }
    if (!path || !*path || (flags != 1 && flags != 2)) {
        fail("Static module open requires a name and RTLD_LAZY or RTLD_NOW"); return NULL;
    }
    const char *name = base_name(path);
    for (size_t i = 0; i < module_count; ++i)
        if (!strcmp(modules[i].name, name)) return &modules[i];
    fail("Requested module is not statically linked and registered"); return NULL;
}
void *nebby_static_module_symbol(void *handle, const char *name) {
    Module *module = valid_handle(handle);
    if (!module || !name || !*name) { fail("Invalid module handle or symbol name"); return NULL; }
    for (size_t i = 0; i < module->count; ++i)
        if (!strcmp(module->symbols[i].name, name)) return module->symbols[i].address;
    fail("Requested symbol is not registered in this static module"); return NULL;
}
int nebby_static_module_close(void *handle) {
    if (!valid_handle(handle)) return fail("Invalid static module handle");
    /* Correct for static storage: linked code cannot be unloaded. */
    return 0;
}
const char *nebby_static_module_error(void) {
    const char *result = error_text;
    error_text = NULL;
    return result;
}

#ifdef __SWITCH__
/* ABI compatibility for unchanged runtime wrappers. No files/code are loaded. */
void *dlopen(const char *path, int flags) { return nebby_static_module_open(path, flags); }
void *dlsym(void *handle, const char *name) { return nebby_static_module_symbol(handle, name); }
int dlclose(void *handle) { return nebby_static_module_close(handle); }
char *dlerror(void) { return (char *)nebby_static_module_error(); }
#endif
