/* Native ABI4 execution proof. Link ALL existing generated translation units,
 * entries.c, and hand/native_input.c; no dynamic loader or interpreter. */
#include <switch.h>
#include <inttypes.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include "recomp.h"

/* Generated code resides in NRO segments, not this heap. The bring-up host
 * needs page tables + validated ExeFS mappings, not the full application RAM. */
u32 __nx_heap_size = 128u * 1024u * 1024u;

#if RECOMP_ABI != 4
#error Moon diagnostic requires the existing ABI4 generated image
#endif

#define ASSETS "sdmc:/switch/nebby/pokemon_moon"
#define MAX_BYTES (64u * 1024u * 1024u)
#define PAGE_COUNT (1u << 20)
extern const uint32_t recomp_abi, recomp_entry_count, recomp_module_count;
extern const Entry recomp_entries[];
extern const Module recomp_modules[];
void moon_input_init(void);
void moon_input_update(void);
bool moon_input_exit(void);

static FILE *log_file;
static jmp_buf boundary;
static Context context;
static uint8_t **reads, **writes;
static uint32_t vfp[32], fpscr;
static uint64_t dispatch_count, lookup_count;
static uint32_t active_entry;
static void *regions[5];
static uint8_t *tls_page;

void moon_log(const char *format, ...) {
    char line[1024];
    va_list args;
    va_start(args, format);
    vsnprintf(line, sizeof(line), format, args);
    va_end(args);
    svcOutputDebugString(line, strlen(line));
    printf("%s", line);
    if (log_file) { fputs(line, log_file); fflush(log_file); }
}

static uint32_t le32(const uint8_t *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void fault(Context *ctx, const char *kind, uint32_t address, uint32_t detail) {
    moon_log("MOON_STOP kind=%s pc=%08" PRIx32 " active_entry=%08" PRIx32
             " address=%08" PRIx32 " detail=%08" PRIx32 " dispatches=%" PRIu64
             " lookups=%" PRIu64 " exit=%" PRIu32 "\n",
             kind, ctx->r[15], active_entry, address, detail, dispatch_count, lookup_count, ctx->exit);
    moon_log("MOON_REGS sp=%08" PRIx32 " lr=%08" PRIx32 " thumb=%u depth=%" PRIu32 "\n",
             ctx->r[13], ctx->r[14], ctx->thumb, ctx->depth);
    longjmp(boundary, 1);
}

static uint32_t read_value(Context *ctx, uint32_t address, unsigned width) {
    uint32_t value = 0;
    for (unsigned i = 0; i < width; ++i) {
        uint32_t at = address + i;
        if (at < address || !reads[at >> 12]) fault(ctx, "unmapped-read", address, width);
        value |= (uint32_t)reads[at >> 12][at & 4095] << (i * 8);
    }
    return value;
}
static uint8_t read8(Context *c, uint32_t a) { return read_value(c, a, 1); }
static uint16_t read16(Context *c, uint32_t a) { return read_value(c, a, 2); }
static uint32_t read32(Context *c, uint32_t a) { return read_value(c, a, 4); }
static void write_value(Context *ctx, uint32_t address, uint32_t value, unsigned width) {
    /* Validate the entire access before modifying any byte. */
    for (unsigned i = 0; i < width; ++i) {
        uint32_t at = address + i;
        if (at < address || !writes[at >> 12]) fault(ctx, "unmapped-or-readonly-write", address, width);
    }
    for (unsigned i = 0; i < width; ++i) {
        uint32_t at = address + i;
        writes[at >> 12][at & 4095] = value >> (i * 8);
    }
}
static void write8(Context *c, uint32_t a, uint8_t v) { write_value(c, a, v, 1); }
static void write16(Context *c, uint32_t a, uint16_t v) { write_value(c, a, v, 2); }
static void write32(Context *c, uint32_t a, uint32_t v) { write_value(c, a, v, 4); }
static void unsupported_instruction(Context *ctx, uint32_t address, uint32_t opcode) {
    fault(ctx, "unsupported-instruction-no-interpreter", address, opcode);
}
static Code find_entry(const Entry *entries, uint32_t count, uint32_t address) {
    uint32_t lo = 0, hi = count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (entries[mid].address < address) lo = mid + 1;
        else hi = mid;
    }
    return lo < count && entries[lo].address == address ? entries[lo].code : NULL;
}
static Code lookup(Context *ctx, uint32_t address) {
    ++lookup_count;
    Code code = find_entry(recomp_entries, recomp_entry_count, address);
    if (code) return code;
    for (uint32_t i = 0; i < recomp_module_count; ++i) {
        const Module *m = &recomp_modules[i];
        uint32_t base = *m->base;
        if (base && address >= base && address - base < m->size) {
            code = find_entry(m->entries, m->count, address - base);
            if (code) return code;
        }
    }
    moon_log("MOON_LOOKUP_MISS address=%08" PRIx32 " lookups=%" PRIu64 "\n", address, lookup_count);
    (void)ctx;
    return NULL;
}
static const Host host = { read8, read16, read32, write8, write16, write32,
                           unsupported_instruction, lookup };

static bool read_file(const char *path, void *buffer, size_t size) {
    FILE *file = fopen(path, "rb");
    if (!file) return false;
    bool ok = fread(buffer, 1, size, file) == size && fgetc(file) == EOF && !ferror(file);
    fclose(file);
    return ok;
}

static bool load_image(void) {
    uint8_t meta[72 + 5 * 24], hash[32];
    FILE *f = fopen(ASSETS "/segments.bin", "rb");
    if (!f) { moon_log("MOON_ASSET_ERROR missing segments.bin\n"); return false; }
    size_t length = fread(meta, 1, sizeof(meta), f);
    bool exact = fgetc(f) == EOF && !ferror(f);
    fclose(f);
    const uint8_t expected_hash[32] = {
        0xfb,0xe0,0xce,0x6d,0xa2,0x15,0x42,0x54,0x2f,0x49,0x64,0x5f,0xff,0x78,0xba,0x1b,
        0x7e,0x5e,0x7c,0xc1,0x72,0xce,0x4d,0xac,0xee,0xb5,0xc2,0x6a,0xb5,0x4a,0xdb,0xa1
    };
    if (!exact || length < 72 || memcmp(meta, "NBYMOON1", 8) || le32(meta+8) != 1 ||
        le32(meta+16) != 0x00175e00 || le32(meta+20) != 0x00040000 || le32(meta+36) ||
        memcmp(meta+40, expected_hash, 32)) goto invalid;
    uint32_t count = le32(meta+12), code_size = le32(meta+32);
    uint32_t entry = le32(meta+24), stack_top = le32(meta+28);
    if (count < 4 || count > 5 || length != 72 + count * 24 || !code_size || code_size > MAX_BYTES ||
        entry != 0x00100000 || stack_top != 0x10000000) goto invalid;
    uint8_t *code = malloc(code_size);
    if (!code) goto invalid;
    if (!read_file(ASSETS "/code.bin", code, code_size)) { free(code); goto invalid; }
    sha256CalculateHash(hash, code, code_size);
    if (memcmp(hash, expected_hash, 32)) { free(code); goto invalid; }
    reads = calloc(PAGE_COUNT, sizeof(*reads));
    writes = calloc(PAGE_COUNT, sizeof(*writes));
    if (!reads || !writes) { free(code); goto invalid; }
    uint64_t total = 0;
    bool entry_mapped = false, stack_mapped = false;
    for (uint32_t i = 0; i < count; ++i) {
        const uint8_t *s = meta + 72 + i * 24;
        uint32_t a = le32(s), size = le32(s+4), off = le32(s+8), bytes = le32(s+12), perm = le32(s+16);
        uint64_t end = (uint64_t)a + size;
        total += size;
        if (a < 0x100000 || (a & 4095) || !size || (size & 4095) || end > 0x10000000 ||
            bytes > size || (uint64_t)off + bytes > code_size || total > MAX_BYTES ||
            (perm != 1 && perm != 3 && perm != 5) || le32(s+20)) { free(code); goto invalid; }
        for (uint32_t p = a >> 12; p < end >> 12; ++p)
            if (reads[p]) { free(code); goto invalid; }
        uint8_t *memory = calloc(1, size);
        if (!memory) { free(code); goto invalid; }
        regions[i] = memory;
        if (bytes) memcpy(memory, code + off, bytes);
        for (uint32_t p = a >> 12; p < end >> 12; ++p) {
            reads[p] = memory + ((p << 12) - a);
            if (perm & 2) writes[p] = reads[p];
        }
        if (entry >= a && entry < end && perm == 5 && bytes) entry_mapped = true;
        if (end == stack_top && perm == 3 && !bytes) stack_mapped = true;
        moon_log("MOON_MAP address=%08" PRIx32 " size=%08" PRIx32 " bytes=%" PRIu32 " perm=%" PRIu32 "\n", a,size,bytes,perm);
    }
    free(code);
    if (!entry_mapped || !stack_mapped) goto invalid;
    context.r[15] = entry;
    context.r[13] = stack_top;
    context.read_pages = reads;
    context.write_pages = writes;
    context.host = &host;
    context.vfp = vfp;
    context.fpscr = &fpscr;
    /* Match NativeProcess::create + AddressSpace::map_tls for the primary
     * ThreadProfile (TLS base 0x1ff82000, zeroed writable 4 KiB page). */
    tls_page = calloc(1, 4096);
    if (!tls_page) goto invalid;
    reads[0x1ff82000u >> 12] = writes[0x1ff82000u >> 12] = tls_page;
    context.tls = 0x1ff82000u;
    moon_log("MOON_TLS address=%08" PRIx32 " size=4096 native-primary-thread-layout=1\n", context.tls);
    moon_log("MOON_ASSETS_VALID program=0004000000175E00 sha256=fbe0ce6da21542542f49645fff78ba1b7e5e7cc172ce4daceeb5c26ab54adba1\n");
    return true;
invalid:
    moon_log("MOON_ASSET_ERROR invalid metadata, bounds, size, allocation, or code hash; execution refused\n");
    return false;
}

static const char *svc_name(uint32_t number) {
    switch (number) {
    case 1: return "ControlMemory";
    case 8: return "CreateThread";
    case 0x2a: return "GetSystemInfo";
    case 0x2b: return "GetProcessInfo";
    case 0x2d: return "ConnectToPort";
    case 0x32: return "SendSyncRequest";
    default: return "unported-3DS-SVC";
    }
}

static void run_image(void) {
    if (setjmp(boundary)) return;
    if (recomp_abi != RECOMP_ABI)
        fault(&context, "linked-abi-mismatch", recomp_abi, RECOMP_ABI);
    for (uint32_t i = 1; i < recomp_entry_count; ++i)
        if (recomp_entries[i-1].address >= recomp_entries[i].address)
            fault(&context, "unsorted-main-entry-table", recomp_entries[i].address, i);
    moon_log("MOON_NATIVE_BEGIN abi=4 entries=%" PRIu32 " modules=%" PRIu32 " pc=%08" PRIx32
             " sp=%08" PRIx32 " diagnostic_only=1\n",
             recomp_entry_count, recomp_module_count, context.r[15], context.r[13]);
    /* ABI4: a generated function may return with EXIT_NONE after RETURN_TO.
     * That is a normal guest return; the host resumes at r15 (the containing
     * function's dispatch label). EXIT_BUDGET likewise resumes at r15. */
    const uint64_t start_tick = armGetSystemTick();
    const uint64_t tick_frequency = armGetSystemTickFreq();
    for (unsigned slice = 0; slice < 4000; ++slice) {
        moon_input_update();
        active_entry = context.r[15] | context.thumb;
        Code code = lookup(&context, active_entry);
        if (!code) fault(&context, "missing-generated-entry", active_entry, 0);
        context.budget = 200000;
        context.exit = EXIT_NONE;
        context.depth = 0;
        ++dispatch_count;
        if (dispatch_count <= 8 || dispatch_count % 1000 == 0)
            moon_log("MOON_DISPATCH count=%" PRIu64 " pc=%08" PRIx32 " thumb=%u\n",
                     dispatch_count, active_entry, context.thumb);
        code(&context);
        if (dispatch_count <= 8)
            moon_log("MOON_RETURN count=%" PRIu64 " pc=%08" PRIx32 " exit=%" PRIu32 " budget=%" PRId32 "\n",
                     dispatch_count, context.r[15], context.exit, context.budget);
        if (context.exit == EXIT_SVC) {
            moon_log("MOON_STOP kind=unsupported-native-service svc=0x%02" PRIx32 " name=%s resume_pc=%08" PRIx32
                     " r0=%08" PRIx32 " r1=%08" PRIx32 " r2=%08" PRIx32 " r3=%08" PRIx32
                     " dispatches=%" PRIu64 " lookups=%" PRIu64 "\n",
                     context.svc, svc_name(context.svc), context.r[15], context.r[0], context.r[1],
                     context.r[2], context.r[3], dispatch_count, lookup_count);
            moon_log("MOON_SVC_SITE pc=%08" PRIx32 " thumb=%u sp=%08" PRIx32 " lr=%08" PRIx32 "\n",
                     context.r[15] - (context.thumb ? 2u : 4u), context.thumb, context.r[13], context.r[14]);
            moon_log("MOON_INCOMPLETE native 3DS kernel/service port required; SVC not executed; no success result fabricated\n");
            return;
        }
        if (context.exit == EXIT_UNWIND)
            fault(&context, "generated-unwind", context.r[15], context.exit);
        if (context.exit != EXIT_NONE && context.exit != EXIT_BUDGET)
            fault(&context, "unexpected-generated-exit", context.r[15], context.exit);
        uint64_t elapsed = armGetSystemTick() - start_tick;
        if (elapsed > tick_frequency * 120u) {
            moon_log("MOON_STOP kind=diagnostic-time-limit elapsed_s=%" PRIu64
                     " dispatches=%" PRIu64 " lookups=%" PRIu64 " pc=%08" PRIx32
                     " (stops the diagnostic only; not a guest result)\n",
                     elapsed / tick_frequency, dispatch_count, lookup_count, context.r[15]);
            return;
        }
        if (!appletMainLoop() || moon_input_exit()) fault(&context, "user-stop", context.r[15], 0);
    }
    fault(&context, "diagnostic-budget-limit", context.r[15], 4000);
}

int main(int argc, char **argv) {
    (void)argc; (void)argv;
    consoleInit(NULL);
    Result result = fsdevMountSdmc();
    mkdir("sdmc:/switch", 0777);
    mkdir("sdmc:/switch/nebby", 0777);
    log_file = fopen("sdmc:/switch/nebby/moon-native.log", "a");
    moon_log("\nMoon native execution diagnostic (not game graphics)\nMOON_START sdmc_result=%08" PRIx32 "\n", result);
    moon_input_init();
    if (load_image()) run_image();
    moon_log("Diagnostic stopped. Press + to exit.\n");
    while (appletMainLoop()) {
        moon_input_update();
        if (moon_input_exit()) break;
        consoleUpdate(NULL);
    }
    if (log_file) fclose(log_file);
    for (unsigned i = 0; i < 5; ++i) free(regions[i]);
    free(tls_page); free(reads); free(writes);
    consoleExit(NULL);
    return 0;
}
