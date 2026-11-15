#include "static_modules.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>

static uint32_t real_value = 0x12345678;
int main(void) {
    const NebbyStaticSymbol symbols[] = {{"value", &real_value}};
    const NebbyStaticSymbol bad[] = {{"bad", NULL}};
    assert(nebby_static_module_register("bad", bad, 1) == -1);
    assert(nebby_static_module_register("libmemory.so", symbols, 1) == 0);
    assert(nebby_static_module_register("libmemory.so", symbols, 1) == -1);
    assert(nebby_static_module_open("libmemory.so", 2) == NULL);
    nebby_static_modules_freeze();
    assert(nebby_static_module_register("another", symbols, 1) == -1);
    void *module = nebby_static_module_open("sdmc:/switch/nebby/libmemory.so", 2);
    assert(module != NULL);
    assert(nebby_static_module_symbol(module, "value") == &real_value);
    assert(*(uint32_t *)nebby_static_module_symbol(module, "value") == 0x12345678);
    assert(nebby_static_module_symbol(module, "missing") == NULL);
    assert(nebby_static_module_error() != NULL);
    assert(nebby_static_module_error() == NULL);
    assert(nebby_static_module_symbol((void *)(uintptr_t)1, "value") == NULL);
    assert(nebby_static_module_open("missing.so", 2) == NULL);
    assert(nebby_static_module_open(NULL, 2) == NULL);
    assert(nebby_static_module_close(NULL) == -1);
    assert(nebby_static_module_close(module) == 0);
    assert(nebby_static_module_symbol(module, "value") == &real_value);
    puts("Static module registry tests passed (no dynamic loading or service stubs)");
}
