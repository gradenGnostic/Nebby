// Real CTR memory service over the static C-ABI registry. No game kernel and no
// simulated guest execution; this exercises the exact dlopen/dlsym boundary the
// existing Rust runtime uses, with the archive linked into the NRO.
#include <switch.h>
#include <cstdarg>
#include <cstdio>
#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include "static_modules.h"

extern "C" {
void *ctr_native_memory_create(uint32_t total, uint32_t application) noexcept;
void ctr_native_memory_destroy(void *p) noexcept;
uint8_t *ctr_native_memory_physical(void *p, uint32_t address, uint32_t size) noexcept;
uint32_t ctr_native_memory_region(void *p, uint32_t region, uint32_t used) noexcept;
uint32_t ctr_native_memory_allocate(void *p, uint32_t region, uint32_t size) noexcept;
bool ctr_native_memory_free(void *p, uint32_t address, uint32_t size) noexcept;
bool ctr_native_memory_map(void *p, uint32_t base, uint32_t physical, uint32_t size,
                           uint32_t permission, uint32_t state) noexcept;
bool ctr_native_memory_unmap(void *p, uint32_t base, uint32_t size) noexcept;
}

static void log_line(const char *format, ...) {
    char text[512];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof(text) - 1, format, args);
    va_end(args);
    size_t length = strlen(text);
    text[length++] = '\n';
    text[length] = 0;
    svcOutputDebugString(text, length);
}

int main(void) {
    const NebbyStaticSymbol memory_symbols[] = {
        {"ctr_native_memory_create", (void *)&ctr_native_memory_create},
        {"ctr_native_memory_destroy", (void *)&ctr_native_memory_destroy},
        {"ctr_native_memory_physical", (void *)&ctr_native_memory_physical},
        {"ctr_native_memory_region", (void *)&ctr_native_memory_region},
        {"ctr_native_memory_allocate", (void *)&ctr_native_memory_allocate},
        {"ctr_native_memory_free", (void *)&ctr_native_memory_free},
        {"ctr_native_memory_map", (void *)&ctr_native_memory_map},
        {"ctr_native_memory_unmap", (void *)&ctr_native_memory_unmap},
    };
    log_line("REGISTRY_SMOKE begin; linking real CTR memory service statically");
    if (nebby_static_module_register("libctr_native_memory.so", memory_symbols,
            sizeof(memory_symbols) / sizeof(memory_symbols[0])) != 0) {
        log_line("REGISTRY_SMOKE FAIL registration: %s", nebby_static_module_error());
        return 1;
    }
    nebby_static_modules_freeze();

    // Third-party modules must not resolve; only the registered one may.
    if (nebby_static_module_open("libctr_native_gsp.so", 2) != NULL) {
        log_line("REGISTRY_SMOKE FAIL unregistered module resolved");
        return 1;
    }
    void *module = nebby_static_module_open("sdmc:/switch/nebby/libctr_native_memory.so", 2);
    if (!module) {
        log_line("REGISTRY_SMOKE FAIL open: %s", nebby_static_module_error());
        return 1;
    }
    using Create = void *(*)(uint32_t, uint32_t);
    using Destroy = void (*)(void *);
    using Allocate = uint32_t (*)(void *, uint32_t, uint32_t);
    auto create = (Create)nebby_static_module_symbol(module, "ctr_native_memory_create");
    auto destroy = (Destroy)nebby_static_module_symbol(module, "ctr_native_memory_destroy");
    auto allocate = (Allocate)nebby_static_module_symbol(module, "ctr_native_memory_allocate");
    if (!create || !destroy || !allocate) {
        log_line("REGISTRY_SMOKE FAIL symbol lookup: %s", nebby_static_module_error());
        return 1;
    }
    if (nebby_static_module_symbol(module, "not_a_real_symbol") != NULL) {
        log_line("REGISTRY_SMOKE FAIL unregistered symbol resolved");
        return 1;
    }

    const uint32_t total = 0x08000000u, application = 0x04000000u;
    void *memory = create(total, application);
    if (!memory) {
        log_line("REGISTRY_SMOKE FAIL memory create");
        return 1;
    }
    uint32_t app_region = ctr_native_memory_region(memory, 0, 0);
    uint32_t sys_region = ctr_native_memory_region(memory, 1, 0);
    uint32_t base_region = ctr_native_memory_region(memory, 2, 0);
    uint32_t address = allocate(memory, 1, 0x2000);
    uint8_t *physical = address >= 0x20000000u
        ? ctr_native_memory_physical(memory, address, 0x2000) : nullptr;
    bool usable = false;
    if (physical) {
        for (uint32_t i = 0; i < 0x2000; ++i) physical[i] = (uint8_t)(i * 31u);
        usable = true;
        for (uint32_t i = 0; i < 0x2000; ++i) {
            if (physical[i] != (uint8_t)(i * 31u)) { usable = false; break; }
        }
    }
    // Valid aligned mapping succeeds; an unaligned base must be rejected.
    bool map_ok = ctr_native_memory_map(memory, 0x1000000, 0x20000000u, 0x1000, 3, 5) &&
                  ctr_native_memory_unmap(memory, 0x1000000, 0x1000);
    bool unaligned_rejected = !ctr_native_memory_map(memory, 0x1001, 0x20000000u, 0x1000, 3, 5);
    bool freed = address >= 0x20000000u && ctr_native_memory_free(memory, address, 0x2000);
    destroy(memory);

    log_line("REGISTRY_SMOKE region_app=%08" PRIx32 " region_system=%08" PRIx32
             " region_base=%08" PRIx32, app_region, sys_region, base_region);
    log_line("REGISTRY_SMOKE allocation=%08" PRIx32 " physical=%p write_readback=%s"
             " map=%s unaligned_map_rejected=%s free=%s",
             address, (void *)physical, usable ? "PASS" : "FAIL",
             map_ok ? "PASS" : "FAIL", unaligned_rejected ? "PASS" : "FAIL",
             freed ? "PASS" : "FAIL");
    const bool ok = app_region == 0x04000000u && sys_region == 0x02000000u &&
                    base_region == 0x02000000u && usable && map_ok && unaligned_rejected && freed;
    log_line("REGISTRY_SMOKE %s", ok ? "ALL PASS: real memory service via static C ABI"
                                     : "FAIL: see values above");
    for (unsigned i = 0; i < 60 && appletMainLoop(); ++i) svcSleepThread(10000000);
    return ok ? 0 : 1;
}
