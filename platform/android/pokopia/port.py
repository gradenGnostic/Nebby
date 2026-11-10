#!/usr/bin/env python3
"""Prepare a separate Android runtime overlay; never edit desktop or generated C."""
from pathlib import Path
import shutil
import os
import tempfile
ROOT=Path(__file__).resolve().parents[3]
PROJECT=ROOT/'workspace/pokopia'
OUT=PROJECT/'android'

def replace(path,old,new):
 p=OUT/'runtime'/path;s=p.read_text()
 if old not in s:raise RuntimeError('Runtime source changed; review Android port: '+path)
 p.write_text(s.replace(old,new))

def prepare():
 global OUT
 destination=OUT
 destination.mkdir(exist_ok=True)
 temporary=tempfile.TemporaryDirectory(prefix='prepare-',dir=destination)
 OUT=Path(temporary.name)
 OUT.mkdir(exist_ok=True)
 shutil.copytree(PROJECT/'source/runtime',OUT/'runtime',dirs_exist_ok=True)
 replace('simd.h','#include <immintrin.h>','#if defined(__x86_64__)\n#include <immintrin.h>\n#endif')
 p=OUT/'runtime/simd.h';s=p.read_text();a=s.index('// MXCSR rounding control');b=s.index('// The thread\'s MXCSR',a)
 block=s[a:b]
 s=s[:a]+'''#if defined(__aarch64__)
// Portable-C lifted FP keeps guest flags in Cpu. Change only rounding for
// directed operations, restoring the thread's previous mode afterwards.
SI unsigned simd_rm_enter(uint64_t fpcr) { unsigned old=fegetround(); fesetround(simd_fe_mode(fpcr)); return old; }
SI void simd_rm_rz(void) { fesetround(FE_TOWARDZERO); }
SI void simd_rm_leave(unsigned old) { fesetround((int)old); }
#else
'''+block+'#endif\n\n'+s[b:];p.write_text(s)
 replace('cpu.h','static inline void rt_fpcr_sync(const Cpu *c) { (void)c; }','''static inline void rt_fpcr_sync(const Cpu *c) {
    // Portable SIMD helpers model DN and directed rounding themselves. Plain
    // host arithmetic runs nearest with the guest's flush-to-zero setting.
    uint64_t cur=rt_get_fpcr(), want=(cur & ~((3ull<<22)|(1ull<<24))) | (c->fpcr & (1ull<<24));
    if(cur!=want) rt_set_fpcr(want);
}''')
 replace('platform/platform.h','    _mm_pause();','    _mm_pause();\n#elif defined(__aarch64__)\n    __asm__ volatile("yield");')
 replace('vk_rec.c','#include <immintrin.h>','// Spin hint comes from platform/platform.h on both ARM64 and x86.')
 replace('vk_rec.c','_mm_pause()','plat_pause()')
 # The x86 async redirect is an optional optimization. Keep the existing
 # cooperative scheduler on ARM64 until a full-register redirect is implemented.
 p=OUT/'runtime/kernel.c';s=p.read_text();a=s.index('#ifdef _WIN32\n__asm__(".text\\n"',s.index('// kern_ap_stub:'));s=s[:a]+'''#if defined(__aarch64__)
void kern_ap_stub(void) { rt_fatal("ARM64 asynchronous redirect is disabled; use cooperative scheduling"); }
#elif defined(_WIN32)
'''+s[a+len('#ifdef _WIN32\n'):];p.write_text(s)
 replace('kernel.c','const char *e = cfg_value("TOTK_ASYNC_PREEMPT");','const char *e = cfg_value("TOTK_ASYNC_PREEMPT");\n#ifdef __aarch64__\n    e = "0";\n#endif')
 p=OUT/'runtime/platform/linux.c';s=p.read_text()
 s=s.replace('u->uc_mcontext.gregs[REG_RIP]','u->uc_mcontext.pc').replace('u->uc_mcontext.gregs[REG_RSP]','u->uc_mcontext.sp').replace('(greg_t)t->to','t->to')
 shutil.copy2(ROOT/'platform/android/pokopia/android_fault.h',OUT/'runtime/android_fault.h')
 s=s.replace('#define _GNU_SOURCE','#define _GNU_SOURCE\n#include "../android_fault.h"')
 s=s.replace('long err = u->uc_mcontext.gregs[REG_ERR];','long err = pokopia_android_fault_flags(u);')
 a=s.index('__asm__(".text\\n"');b=s.index('static __thread PlatFiber *fiber_cur;',a)
 s=s[:a]+'extern void plat_fiber_swap(void **save, void *to);\nextern void plat_fiber_entry(void);\n\n'+s[b:]
 a=s.index('    uint64_t *sp = top - 10;');b=s.index('    f->sp = sp;',a)
 s=s[:a]+'''    // fiber_arm64.S: x19-x30, d8-d15, FPCR/FPSR, aligned to 16.
    uint64_t *sp = top - 24;
    memset(sp,0,24*sizeof *sp);
    sp[0]=(uintptr_t)fn; sp[1]=(uintptr_t)arg; sp[11]=(uintptr_t)plat_fiber_entry;
'''+s[b:]
 # bionic offers pthread_timedjoin_np since API 26; affinity works through sched.
 p.write_text(s)
 replace('main.c','    __builtin_cpu_init();','#if defined(__aarch64__)\n    printf("cpu: ARM64 native generated C\\n");\n#else\n    __builtin_cpu_init();')
 replace('main.c','    CHECK(ok, "the lifted code is built for x86-64-v3");','    CHECK(ok, "the lifted code is built for x86-64-v3");\n#endif')
 replace('platform/linux.c','    volatile int32_t tid;','    volatile int32_t finished;\n    volatile int32_t tid;')
 replace('platform/linux.c','    t->fn(t->arg);','    t->fn(t->arg);\n    __atomic_store_n(&t->finished, 1, __ATOMIC_RELEASE);')
 p=OUT/'runtime/platform/linux.c';s=p.read_text();a=s.index('    struct timespec at;',s.index('int plat_thread_join_ns'));b=s.index('    free(t);',a)
 s=s[:a]+'''    uint64_t end=plat_now_ns()+ns;
    while(!__atomic_load_n(&t->finished,__ATOMIC_ACQUIRE)) {
        if(plat_now_ns()>=end)return 0;
        struct timespec delay={0,100000}; nanosleep(&delay,0);
    }
    pthread_join(t->t,0);
'''+s[b:]
 s=s.replace('pthread_getaffinity_np(th, sizeof old, &old)','sched_getaffinity(pthread_gettid_np(th), sizeof old, &old)').replace('pthread_setaffinity_np(th, sizeof set, &set)','sched_setaffinity(pthread_gettid_np(th), sizeof set, &set)')
 p.write_text(s)
 replace('platform/linux.c','    ssize_t n = readlink("/proc/self/exe", out, cap - 1);','    const char *root=getenv("POKOPIA_ANDROID_RUNTIME_DIR");\n    if(root) return snprintf(out,cap,"%s/pokopia",root)>0;\n    ssize_t n = readlink("/proc/self/exe", out, cap - 1);')
 replace('input.c','    script_apply(&b, sl, sr);','''    // Nebby's existing Android controls supply actual analog axes/button state.
    extern void pokopia_android_input_state(uint64_t *, int32_t *);
    uint64_t ab=0; int32_t axes[4]={0};
    pokopia_android_input_state(&ab,axes); b|=ab;
    pick(&sl[0],&sl[1],axes[0],axes[1]); pick(&sr[0],&sr[1],axes[2],axes[3]);
    script_apply(&b, sl, sr);''')
 inc=OUT/'include';inc.mkdir(exist_ok=True)
 for name in ['vulkan','vk_video']:
  shutil.copytree(ROOT/'workspace/static-recomp-work/native-renderer/vendor/vulkan_headers/include'/name,inc/name,dirs_exist_ok=True)
 shutil.copytree(PROJECT/'deps/opus-1.3.1/include',inc/'opus',dirs_exist_ok=True)
 for name in ['bc_decode.c','bc_decode.h','third_party/bcdec.h']:
  dst=OUT/'runtime'/name;dst.parent.mkdir(parents=True,exist_ok=True)
  shutil.copy2(ROOT/'platform/android/pokopia'/name,dst)
 replace('tex.h','    uint8_t expand_rgb;','    VkFormat bc_format; uint32_t bc_bpp; // CPU-decoded BC on devices without the format\n    uint8_t expand_rgb;')
 replace('vk_formats.c','#include "tex.h"','#include "bc_decode.h"\n#include "tex.h"')
 replace('vk_formats.c','    o->vk = o->ideal = r->vk;','''    o->vk = o->ideal = r->vk;
    if (r->vk >= VK_FORMAT_BC1_RGB_UNORM_BLOCK && r->vk <= VK_FORMAT_BC7_SRGB_BLOCK && vk_ctx()) {
        VkFormatProperties fp; vkGetPhysicalDeviceFormatProperties(vk_ctx()->phys,r->vk,&fp);
        if ((fp.optimalTilingFeatures & o->need) != o->need) {
            o->bc_format=r->vk; o->vk=pokopia_bc_target(r->vk,&o->bc_bpp);
            o->note="BC CPU decode into matching uncompressed color space/channel format";
        }
    }''')
 replace('vk_texture.c','#include "cfg.h"','#include "bc_decode.h"\n#include "cfg.h"')
 replace('vk_texture.c','agpu ? raw : astc ? texels * 4','e->f.bc_bpp ? texels * e->f.bc_bpp : agpu ? raw : astc ? texels * 4')
 replace('vk_texture.c','(astc && !agpu) || rgb ? malloc(raw)','(astc && !agpu) || rgb || e->f.bc_bpp ? malloc(raw)')
 replace('vk_texture.c','            } else if (rgb) {\n                expand_rgb','''            } else if (e->f.bc_bpp) {
                for(uint32_t z=0;z<sl;z++)
                    if(!pokopia_bc_decode(e->f.bc_format,tmp+(size_t)z*rb*rows,w,h,dst+(size_t)z*w*h*e->f.bc_bpp))
                        rt_fatal("BC texture decode failed");
                rg[k].bufferRowLength=w; rg[k].bufferImageHeight=h;
            } else if (rgb) {
                expand_rgb''')
 replace('vk_texture.c','    if (e->f.astc_bw && !write) {','    if ((e->f.astc_bw || e->f.bc_bpp) && !write) {')
 replace('vk_texture.c','size_t texels = (size_t)w * h, ib = agpu ? 0','size_t texels = (size_t)w * h, ib = e->f.bc_bpp ? e->f.bc_bpp : agpu ? 0')
 replace('vk_texture.c','            } else if (rgb) {\n                for (size_t y = 0; y < g->hb; y++) expand_rgb','''            } else if (e->f.bc_bpp) {
                uint8_t *tight=malloc(g->wb*g->hb); if(!tight)rt_fatal("BC region staging allocation");
                for(size_t y=0;y<g->hb;y++)memcpy(tight+y*g->wb,m+y*g->row,g->wb);
                if(!pokopia_bc_decode(e->f.bc_format,tight,w,h,s))rt_fatal("BC region decode failed");
                free(tight);
            } else if (rgb) {
                for (size_t y = 0; y < g->hb; y++) expand_rgb''')
 p=OUT/'runtime/input.c'
 p.write_text(p.read_text()+'\n#include "gfx.h"\nuint64_t pokopia_input_frame_count(void){return __atomic_load_n(&gfx_counters.frames,__ATOMIC_RELAXED); }\n')
 replace('ov_input.c','        input_poll(&s.buttons, &s.lx, &s.ly, &s.rx, &s.ry);', '        input_poll(&s.buttons, &s.lx, &s.ly, &s.rx, &s.ry);\n        static uint64_t seen_buttons;if(s.buttons!=seen_buttons&&s.buttons)rt_log("Android npad id=%#x style=%#x buttons=%#llx",id,want,(unsigned long long)s.buttons);seen_buttons=s.buttons;')
 # Preserve real shader requests even when the Android offline translator is
 # unavailable. Previously in_store ran only after successful translation,
 # leaving unseen gameplay variants impossible to prepare from device evidence.
 replace('gfx_shader.c','    if (!ok) return fail("translator unavailable", hex);','    if (!ok) { in_store(r->iid, stage, control, code, r, a); return fail("translator unavailable", hex); }')
 import mali
 mali.apply(OUT/'runtime',ROOT/'platform/android/pokopia')
 # Publish complete files atomically. Never truncate headers while a compiler
 # in another build reads them; unchanged files are left alone.
 for src in OUT.rglob('*'):
  if not src.is_file():continue
  dst=destination/src.relative_to(OUT);dst.parent.mkdir(parents=True,exist_ok=True)
  if dst.exists() and src.read_bytes()==dst.read_bytes():continue
  pending=dst.with_name(dst.name+'.'+str(os.getpid())+'.tmp')
  shutil.copy2(src,pending);pending.replace(dst)
 OUT=destination
 temporary.cleanup()
 print(OUT/'runtime')
if __name__=='__main__':prepare()
