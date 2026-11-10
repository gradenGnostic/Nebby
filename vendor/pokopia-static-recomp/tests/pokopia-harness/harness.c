// Minimal harness: run one generated Pokopia function with guest memory mapped at its guest addresses
// ("guest addresses are host addresses" in runtime/cpu.h), then dump the CPU state for comparison.
#define _GNU_SOURCE
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>

#include "cpu.h"

volatile int g_fnprof = 0;
void fnprof_hit(uint64_t a, uint64_t lr, uint64_t x0) { (void)a; (void)lr; (void)x0; }

extern void f_70000043e4(Cpu *);
extern void f_700000311c(Cpu *);
extern void f_7000003128(Cpu *);
extern void f_70000002a0(Cpu *);
void (*lookup_fn(unsigned long long addr))(Cpu *);

#define TEXT_BASE 0x7000000000ull
#define RODATA_OFF 0x274a000ull
#define DATA_OFF 0x322a000ull
#define BSS_SIZE 0x854140ull
#define STACK_BASE 0x7ff0000000ull
#define STACK_SIZE 0x100000ull

static uint64_t fnv(const uint8_t *p, size_t n) {
    uint64_t h = 0xcbf29ce484222325ull;
    for (size_t i = 0; i < n; i++) { h ^= p[i]; h *= 0x100000001b3ull; }
    return h;
}

int main(int argc, char **argv) {
    if (argc < 4) { fprintf(stderr, "usage: %s <text.bin> <function-hex> <seed>\n", argv[0]); return 2; }
    const char *text = argv[1];
    uint64_t entry = strtoull(argv[2], NULL, 0);
    uint64_t seed = strtoull(argv[3], NULL, 0);

    int fd = open(text, O_RDONLY);
    if (fd < 0) { perror(text); return 2; }
    off_t n = lseek(fd, 0, SEEK_END);
    lseek(fd, 0, SEEK_SET);

    void *t = mmap((void *)TEXT_BASE, (size_t)n, PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE | MAP_NORESERVE, -1, 0);
    if (t == MAP_FAILED) { perror("mmap text"); return 2; }
    if (read(fd, t, (size_t)n) != n) { perror("read text"); return 2; }
    close(fd);

    // rodata and data live at fixed offsets from the module base, exactly as the loader maps them
    {
        const char *dir = getenv("POKOPIA_DECOMP");
        const struct { const char *ext; size_t off; } secs[] = {
            {"rodata", RODATA_OFF}, {"data", DATA_OFF},
        };
        for (size_t i = 0; i < 2; i++) {
            char path[1024];
            snprintf(path, sizeof path, "%s/main.%s", dir ? dir : ".", secs[i].ext);
            FILE *f = fopen(path, "rb");
            if (!f) { fprintf(stderr, "missing %s\n", path); return 2; }
            fseek(f, 0, SEEK_END);
            long sz = ftell(f);
            fseek(f, 0, SEEK_SET);
            void *m = mmap((void *)(TEXT_BASE + secs[i].off), (size_t)sz, PROT_READ | PROT_WRITE,
                           MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE | MAP_NORESERVE, -1, 0);
            if (m == MAP_FAILED) { perror("mmap section"); return 2; }
            if (fread(m, 1, (size_t)sz, f) != (size_t)sz) { perror("read section"); return 2; }
            fclose(f);
        }
        uint64_t bss_off = (DATA_OFF + 0x2a1ec0ull + 0xFFFull) & ~0xFFFull;
        void *bss = mmap((void *)(TEXT_BASE + bss_off), BSS_SIZE, PROT_READ | PROT_WRITE,
                         MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE | MAP_NORESERVE, -1, 0);
        if (bss == MAP_FAILED) { perror("mmap bss"); return 2; }
    }
    void *st = mmap((void *)STACK_BASE, STACK_SIZE, PROT_READ | PROT_WRITE,
                    MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    if (st == MAP_FAILED) { perror("mmap stack"); return 2; }
    for (uint64_t a = 0; a < STACK_SIZE; a += 8) {
        *(uint64_t *)((uint8_t *)st + a) = a ^ (seed * 0x9e3779b97f4a7c15ull);
    }

    Cpu c;
    memset(&c, 0, sizeof c);
    for (int i = 0; i < 8; i++) c.x[i] = seed * 0x100000001b3ull + (uint64_t)i * 0x0101010101010101ull;
    for (int i = 8; i < 30; i++) c.x[i] = 0x1000ull + (uint64_t)i;
    c.sp = STACK_BASE + STACK_SIZE - 0x100;
    c.pc = entry;
    c.nzcv = 0;
    c.tpidr = 0x1234;
    c.tpidrro = 0x5678;

    switch (entry) {
    case 0x70000043e4ull: f_70000043e4(&c); break;
    case 0x700000311cull: f_700000311c(&c); break;
    case 0x7000003128ull: f_7000003128(&c); break;
    case 0x70000002a0ull: f_70000002a0(&c); break;
    default: {
        void (*fn)(Cpu *) = lookup_fn(entry);
        if (!fn) { fprintf(stderr, "no symbol for %#" PRIx64 "\n", entry); return 2; }
        fn(&c);
        break;
    }
    }

    for (int i = 0; i < 31; i++) printf("x%d=0x%016" PRIx64 "\n", i, c.x[i]);
    printf("sp=0x%016" PRIx64 "\n", c.sp);
    printf("nzcv=0x%016" PRIx64 "\n", c.nzcv & 0xf0000000ull);
    printf("stack_hash=0x%016" PRIx64 "\n", fnv((const uint8_t *)st, STACK_SIZE));
    return 0;
}
