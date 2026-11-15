/* Standalone diagnostic: libnx startup and a real deko3d shader triangle. */
#include <switch.h>
#include <deko3d.h>
#include <errno.h>
#include <inttypes.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

/* Do not map/zero the entire ~3.2 GiB application heap for a tiny test.
 * A bounded heap also leaves host RAM available for emulator compilation. */
u32 __nx_heap_size = 64u * 1024u * 1024u;

enum { Width = 1280, Height = 720, Slots = 2,
       CodeBytes = 65536, CommandBytes = 16384 };
static FILE *log_file;
static DkDevice device;
static DkQueue queue;
static DkSwapchain swapchain;
static DkMemBlock images_mem, code_mem, commands_mem;
static DkCmdBuf commands;
static DkImage images[Slots];
static DkShader vertex, fragment;
static DkCmdList lists[Slots];
static uint32_t code_used;
static uint64_t presents;

static void log_line(const char *format, ...)
{
    char text[1024];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof(text) - 1, format, args);
    va_end(args);
    size_t length = strlen(text);
    text[length++] = '\n';
    text[length] = 0;
    svcOutputDebugString(text, length);
    if (log_file && (fwrite(text, 1, length, log_file) != length || fflush(log_file))) {
        const char failure[] = "PROBE ERROR log file write/flush failed; debug output continues\n";
        svcOutputDebugString(failure, sizeof(failure) - 1);
        fclose(log_file);
        log_file = NULL;
    }
}

static bool fail(const char *operation)
{
    log_line("PROBE ERROR %s (errno=%d: %s)", operation, errno, strerror(errno));
    return false;
}

static void debug_callback(void *data, const char *context, DkResult result, const char *message)
{
    (void)data;
    log_line("PROBE DEKO context=%s result=%d message=%s", context ? context : "?",
             (int)result, message ? message : "?");
    /* A fatal deko validation callback must not return or re-enter deko. */
    if (result != DkResult_Success)
        svcExitProcess();
}

static bool make_directory(const char *path)
{
    if (mkdir(path, 0777) == 0) return true;
    if (errno == EEXIST) {
        struct stat st;
        if (stat(path, &st) == 0 && S_ISDIR(st.st_mode)) return true;
    }
    return fail(path);
}

static void open_log(void)
{
    if (!fsdevGetDeviceFileSystem("sdmc")) {
        Result rc = fsdevMountSdmc();
        if (R_FAILED(rc)) {
            log_line("PROBE ERROR fsdevMountSdmc result=0x%08" PRIx32, rc);
            return;
        }
    }
    if (!make_directory("sdmc:/switch") || !make_directory("sdmc:/switch/nebby") ||
        !make_directory("sdmc:/switch/nebby/logs")) return;
    log_file = fopen("sdmc:/switch/nebby/logs/probe.log", "a");
    if (!log_file) fail("open probe.log");
}

static void memory_info(const char *phase)
{
    const InfoType types[] = { InfoType_HeapRegionAddress, InfoType_HeapRegionSize,
                              InfoType_TotalMemorySize, InfoType_UsedMemorySize };
    const char *names[] = { "heap_address", "heap_region_bytes", "total_memory_bytes", "used_memory_bytes" };
    for (unsigned i = 0; i < sizeof(types) / sizeof(types[0]); ++i) {
        u64 value = 0;
        Result rc = svcGetInfo(&value, types[i], CUR_PROCESS_HANDLE, 0);
        if (R_SUCCEEDED(rc))
            log_line("PROBE MEMORY phase=%s %s=0x%" PRIx64 " (%" PRIu64 ")", phase, names[i], value, value);
        else
            log_line("PROBE MEMORY phase=%s %s query_failed=0x%08" PRIx32, phase, names[i], rc);
    }
}

static bool load_shader(DkShader *shader, const char *path, DkStage stage)
{
    FILE *file = fopen(path, "rb");
    if (!file) return fail(path);
    bool ok = false;
    if (fseek(file, 0, SEEK_END)) goto done;
    long length = ftell(file);
    if (length <= 0 || fseek(file, 0, SEEK_SET)) goto done;
    uint32_t offset = (code_used + DK_SHADER_CODE_ALIGNMENT - 1) & ~(DK_SHADER_CODE_ALIGNMENT - 1);
    if (offset > CodeBytes - DK_SHADER_CODE_UNUSABLE_SIZE ||
        (unsigned long)length > CodeBytes - DK_SHADER_CODE_UNUSABLE_SIZE - offset) {
        log_line("PROBE ERROR shader exceeds code capacity: %s bytes=%ld", path, length);
        goto done;
    }
    uint8_t *base = dkMemBlockGetCpuAddr(code_mem);
    if (!base || fread(base + offset, 1, (size_t)length, file) != (size_t)length) goto done;
    DkShaderMaker maker;
    dkShaderMakerDefaults(&maker, code_mem, offset);
    dkShaderInitialize(shader, &maker);
    if (!dkShaderIsValid(shader) || dkShaderGetStage(shader) != stage) goto done;
    code_used = offset + (uint32_t)length;
    log_line("PROBE SHADER loaded=%s bytes=%ld offset=%" PRIu32, path, length, offset);
    ok = true;
done:
    if (fclose(file)) ok = false;
    return ok ? true : fail(path);
}

static bool graphics_init(void)
{
    DkDeviceMaker dm;
    dkDeviceMakerDefaults(&dm);
    dm.cbDebug = debug_callback;
    device = dkDeviceCreate(&dm);
    if (!device) return fail("dkDeviceCreate");

    DkImageLayoutMaker lm;
    dkImageLayoutMakerDefaults(&lm, device);
    lm.flags = DkImageFlags_UsageRender | DkImageFlags_UsagePresent | DkImageFlags_HwCompression;
    lm.format = DkImageFormat_RGBA8_Unorm;
    lm.dimensions[0] = Width;
    lm.dimensions[1] = Height;
    DkImageLayout layout;
    dkImageLayoutInitialize(&layout, &lm);
    uint32_t align = dkImageLayoutGetAlignment(&layout);
    uint32_t size = dkImageLayoutGetSize(&layout);
    if (!align || !size || size > UINT32_MAX - align) return fail("image layout size/alignment");
    size = (size + align - 1) & ~(align - 1);
    if (size > UINT32_MAX / Slots) return fail("framebuffer size overflow");
    DkMemBlockMaker mm;
    dkMemBlockMakerDefaults(&mm, device, size * Slots);
    mm.flags = DkMemBlockFlags_GpuCached | DkMemBlockFlags_Image;
    images_mem = dkMemBlockCreate(&mm);
    if (!images_mem) return fail("framebuffer allocation");
    const DkImage *image_ptrs[Slots];
    for (unsigned i = 0; i < Slots; ++i) {
        dkImageInitialize(&images[i], &layout, images_mem, size * i);
        image_ptrs[i] = &images[i];
    }
    DkSwapchainMaker sm;
    dkSwapchainMakerDefaults(&sm, device, nwindowGetDefault(), image_ptrs, Slots);
    swapchain = dkSwapchainCreate(&sm);
    if (!swapchain) return fail("dkSwapchainCreate");
    dkMemBlockMakerDefaults(&mm, device, CodeBytes);
    mm.flags = DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached | DkMemBlockFlags_Code;
    code_mem = dkMemBlockCreate(&mm);
    if (!code_mem) return fail("shader code allocation");
    if (!load_shader(&vertex, "romfs:/shaders/triangle_vsh.dksh", DkStage_Vertex) ||
        !load_shader(&fragment, "romfs:/shaders/color_fsh.dksh", DkStage_Fragment)) return false;

    dkMemBlockMakerDefaults(&mm, device, CommandBytes);
    mm.flags = DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached;
    commands_mem = dkMemBlockCreate(&mm);
    if (!commands_mem) return fail("command memory allocation");
    DkCmdBufMaker cm;
    dkCmdBufMakerDefaults(&cm, device);
    commands = dkCmdBufCreate(&cm);
    if (!commands) return fail("dkCmdBufCreate");
    dkCmdBufAddMemory(commands, commands_mem, 0, CommandBytes);

    DkViewport viewport = { 0, 0, Width, Height, 0, 1 };
    DkScissor scissor = { 0, 0, Width, Height };
    DkRasterizerState raster;
    DkColorState color;
    DkColorWriteState write;
    dkRasterizerStateDefaults(&raster);
    dkColorStateDefaults(&color);
    dkColorWriteStateDefaults(&write);
    const DkShader *shaders[] = { &vertex, &fragment };
    for (unsigned i = 0; i < Slots; ++i) {
        DkImageView view;
        dkImageViewDefaults(&view, &images[i]);
        dkCmdBufBindRenderTarget(commands, &view, NULL);
        dkCmdBufSetViewports(commands, 0, &viewport, 1);
        dkCmdBufSetScissors(commands, 0, &scissor, 1);
        dkCmdBufClearColorFloat(commands, 0, DkColorMask_RGBA, 0.025f, 0.04f, 0.08f, 1.0f);
        dkCmdBufBindShaders(commands, DkStageFlag_GraphicsMask, shaders, 2);
        dkCmdBufBindRasterizerState(commands, &raster);
        dkCmdBufBindColorState(commands, &color);
        dkCmdBufBindColorWriteState(commands, &write);
        dkCmdBufDraw(commands, DkPrimitive_Triangles, 3, 1, 0, 0);
        lists[i] = dkCmdBufFinishList(commands);
        if (!lists[i]) return fail("dkCmdBufFinishList");
    }
    DkQueueMaker qm;
    dkQueueMakerDefaults(&qm, device);
    qm.flags = DkQueueFlags_Graphics;
    queue = dkQueueCreate(&qm);
    if (!queue) return fail("dkQueueCreate");
    log_line("PROBE B_READY deko3d=%dx%d slots=%d framebuffer_bytes=%" PRIu32 " code_bytes=%d command_bytes=%d",
             Width, Height, Slots, dkMemBlockGetSize(images_mem), CodeBytes, CommandBytes);
    return true;
}

static void graphics_exit(void)
{
    if (queue) {
        if (!dkQueueIsInErrorState(queue)) dkQueueWaitIdle(queue);
        dkQueueDestroy(queue);
    }
    if (commands) dkCmdBufDestroy(commands);
    if (commands_mem) dkMemBlockDestroy(commands_mem);
    if (code_mem) dkMemBlockDestroy(code_mem);
    if (swapchain) dkSwapchainDestroy(swapchain);
    if (images_mem) dkMemBlockDestroy(images_mem);
    if (device) dkDeviceDestroy(device);
}

int main(int argc, char **argv)
{
    log_line("PROBE BOOT diagnostic libnx main reached");
    open_log();
    log_line("PROBE START nebby_switch_probe diagnostic (libnx default runtime initialization completed)");
    uint64_t frame_limit = 3600;
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--frames") || i + 1 >= argc) {
            log_line("PROBE ERROR usage: nebby_switch_probe [--frames N] (0=unlimited)");
            if (log_file) fclose(log_file);
            return 1;
        }
        char *end;
        const char *value = argv[++i];
        errno = 0;
        unsigned long long parsed = strtoull(value, &end, 10);
        if (errno || !*value || *value == '-' || *end) {
            log_line("PROBE ERROR invalid frame limit: %s", value);
            if (log_file) fclose(log_file);
            return 1;
        }
        frame_limit = parsed;
    }
    memory_info("startup");
    void *allocation = malloc(4096);
    if (!allocation) {
        fail("libnx heap malloc(4096)");
        if (log_file) fclose(log_file);
        return 1;
    }
    volatile uint8_t *heap_test = allocation;
    for (unsigned i = 0; i < 4096; ++i) heap_test[i] = 0xa5;
    unsigned checksum = 0;
    for (unsigned i = 0; i < 4096; ++i) checksum += heap_test[i];
    log_line("PROBE A_HEAP malloc_bytes=4096 address=%p checksum=%u", allocation, checksum);
    if (checksum != 4096 * 0xa5) {
        free(allocation);
        fail("heap readback checksum");
        if (log_file) fclose(log_file);
        return 1;
    }
    free(allocation);
    Result rc = romfsInit();
    if (R_FAILED(rc)) {
        log_line("PROBE ERROR romfsInit result=0x%08" PRIx32, rc);
        if (log_file) fclose(log_file);
        return 1;
    }
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);
    hidInitializeTouchScreen();
    log_line("PROBE A_READY romfs=ok pad=initialized touch=initialized log_sd=%s frame_limit=%" PRIu64,
             log_file ? "open" : "unavailable", frame_limit);
    int status = 1;
    const char *reason = "graphics_init_failed";
    if (!graphics_init()) goto cleanup;
    memory_info("graphics_ready");
    status = 0;
    reason = "applet_exit";
    s32 previous_touches = 0;
    while ((!frame_limit || presents < frame_limit) && appletMainLoop()) {
        padUpdate(&pad);
        u64 down = padGetButtonsDown(&pad), up = padGetButtonsUp(&pad);
        if (down || up)
            log_line("PROBE INPUT presents=%" PRIu64 " down=0x%016" PRIx64 " up=0x%016" PRIx64,
                     presents, down, up);
        HidTouchScreenState touch = {0};
        s32 samples = hidGetTouchScreenStates(&touch, 1);
        if (samples > 0) {
            if (touch.count != previous_touches || (touch.count && presents % 120 == 0))
                log_line("PROBE TOUCH presents=%" PRIu64 " count=%" PRId32 " x=%" PRIu32 " y=%" PRIu32,
                         presents, touch.count, touch.count > 0 ? touch.touches[0].x : 0,
                         touch.count > 0 ? touch.touches[0].y : 0);
            previous_touches = touch.count;
        }
        if (down & HidNpadButton_Plus) { reason = "plus"; break; }
        if (dkQueueIsInErrorState(queue)) { status = 1; reason = "queue_error"; break; }
        int slot = dkQueueAcquireImage(queue, swapchain);
        if (slot < 0 || slot >= Slots || dkQueueIsInErrorState(queue)) {
            log_line("PROBE ERROR acquire slot=%d", slot);
            status = 1; reason = "acquire_failed"; break;
        }
        dkQueueSubmitCommands(queue, lists[slot]);
        if (dkQueueIsInErrorState(queue)) { status = 1; reason = "submit_error"; break; }
        dkQueuePresentImage(queue, swapchain, slot);
        if (dkQueueIsInErrorState(queue)) { status = 1; reason = "present_error"; break; }
        ++presents;
        if (presents == 1 || presents % 120 == 0) {
            log_line("PROBE B_PRESENT presents=%" PRIu64 " slot=%d", presents, slot);
            if (presents % 120 == 0) memory_info("running");
        }
    }
    if (frame_limit && presents == frame_limit) reason = "frame_limit";
cleanup:
    graphics_exit();
    romfsExit();
    log_line("PROBE EXIT status=%d reason=%s presents=%" PRIu64, status, reason, presents);
    if (log_file && fclose(log_file)) {
        log_file = NULL;
        fail("close probe.log");
        return 1;
    }
    return status;
}
