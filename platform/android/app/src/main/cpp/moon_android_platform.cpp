// Android platform layer for the native Pokemon Moon static recompilation.
//
// Boundary responsibilities only:
//  - Android lifecycle (surface create/destroy, pause/resume, shutdown)
//  - Vulkan surface from ANativeWindow (VK_KHR_android_surface; the same
//    Vulkan backend TriAevum uses on desktop, adapted to Android surfaces)
//  - Touchscreen/controller HID bitmask using the native input contract
//    (runtime/src/platform/input.rs + gamepad.rs MAP bits)
//  - App-private storage root + development-only CXI path pointer
//    (the CXI is never bundled, uploaded or committed)
//
// What this file does NOT do:
//  - It never emulates the 3DS (no Citra/Azahar/Zakuro code paths).
//  - It never fabricates Moon frames: the only image this layer can draw
//    without the recompiled game is a labelled Vulkan self-test clear.
//    Gameplay requires the ARM64 recompiled game + readable CXI (see
//    PORT_STATE.md for the exact blockers).

#include <android/log.h>
#include <android/native_window.h>
#include <android/native_window_jni.h>
#include <jni.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <dlfcn.h>
#include <mutex>
#include <string>
#include <vector>

#include <vulkan/vulkan.h>
#include <vulkan/vulkan_android.h>

#define LOG_TAG "NebbyMoonNative"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGW(...) __android_log_print(ANDROID_LOG_WARN, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

extern "C" void* SDL_AndroidGetJNIEnv();
extern "C" void* SDL_AndroidGetActivity();
static jobject audio_activity = nullptr;

// Use the NDK's typed JNI functions, never hard-coded function-table slots.
// Called on SDL's game thread; the global activity outlives the audio stream.
extern "C" bool moon_android_audio_context(void** vm_out, void** activity_out) {
    auto* env = static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());
    if (!env || !vm_out || !activity_out) return false;
    JavaVM* vm = nullptr;
    if (env->GetJavaVM(&vm) != JNI_OK) return false;
    auto activity = static_cast<jobject>(SDL_AndroidGetActivity());
    if (!activity) return false;
    if (!audio_activity) audio_activity = env->NewGlobalRef(activity);
    env->DeleteLocalRef(activity);
    if (!audio_activity) return false;
    *vm_out = vm; *activity_out = audio_activity;
    return true;
}
extern "C" void moon_android_release_audio_context() {
    auto* env = static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());
    if (env && audio_activity) env->DeleteGlobalRef(audio_activity);
    audio_activity = nullptr;
}

namespace {

// ---------------------------------------------------------------- state

struct PlatformState {
    std::mutex mutex;
    ANativeWindow* window = nullptr;
    int width = 0;
    int height = 0;
    bool paused = false;
    std::atomic<uint32_t> buttons{0};
    // latched press edges, retired by the game thread (mirrors the desktop
    // native-input edge-retire discipline in platform/input.rs)
    std::atomic<uint32_t> pressed{0};
    std::string storage_dir;
    std::string cxi_path;
    bool vulkan_probed = false;
    std::string vulkan_report;
    bool surface_bound = false;
    std::string surface_report;
};

PlatformState& State() {
    static PlatformState state;
    return state;
}

std::string JniToString(JNIEnv* env, jstring value) {
    if (!value) return {};
    const char* chars = env->GetStringUTFChars(value, nullptr);
    std::string out = chars ? chars : "";
    if (chars) env->ReleaseStringUTFChars(value, chars);
    return out;
}

// ---------------------------------------------------------------- vulkan probe
//
// Honest capability probe: instance extensions, Android surface support and a
// graphics+present queue on a real physical device. Runs against the actual
// Vulkan loader/driver on the device (SwiftShader in the emulator, Mali on
// the Samsung A25 5G target).

bool HasExtension(const std::vector<VkExtensionProperties>& list, const char* name) {
    for (const auto& e : list)
        if (std::strcmp(e.extensionName, name) == 0) return true;
    return false;
}

std::string ProbeVulkan(ANativeWindow* window) {
    uint32_t ext_count = 0;
    if (vkEnumerateInstanceExtensionProperties(nullptr, &ext_count, nullptr) != VK_SUCCESS)
        return "vulkan=unavailable (enumerate failed)";
    std::vector<VkExtensionProperties> exts(ext_count);
    vkEnumerateInstanceExtensionProperties(nullptr, &ext_count, exts.data());

    const bool has_surface = HasExtension(exts, VK_KHR_SURFACE_EXTENSION_NAME);
    const bool has_android = HasExtension(exts, VK_KHR_ANDROID_SURFACE_EXTENSION_NAME);
    if (!has_surface || !has_android) {
        char buf[256];
        std::snprintf(buf, sizeof(buf),
                      "vulkan=missing-surface-extensions surface=%d android_surface=%d",
                      (int)has_surface, (int)has_android);
        return buf;
    }

    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.pApplicationName = "NebbyMoon";
    app.apiVersion = VK_API_VERSION_1_1;
    const char* want_ext[] = {VK_KHR_SURFACE_EXTENSION_NAME,
                              VK_KHR_ANDROID_SURFACE_EXTENSION_NAME};
    VkInstanceCreateInfo ici{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    ici.pApplicationInfo = &app;
    ici.enabledExtensionCount = 2;
    ici.ppEnabledExtensionNames = want_ext;
    VkInstance instance = VK_NULL_HANDLE;
    if (vkCreateInstance(&ici, nullptr, &instance) != VK_SUCCESS)
        return "vulkan=instance-create-failed";

    std::string report;
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    if (window) {
        VkAndroidSurfaceCreateInfoKHR sci{VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR};
        sci.window = window;
        if (vkCreateAndroidSurfaceKHR(instance, &sci, nullptr, &surface) != VK_SUCCESS) {
            vkDestroyInstance(instance, nullptr);
            return "vulkan=android-surface-create-failed";
        }
    }

    uint32_t gpu_count = 0;
    vkEnumeratePhysicalDevices(instance, &gpu_count, nullptr);
    std::vector<VkPhysicalDevice> gpus(gpu_count);
    if (gpu_count) vkEnumeratePhysicalDevices(instance, &gpu_count, gpus.data());

    int presentable = 0;
    std::string first_device = "none";
    for (uint32_t i = 0; i < gpu_count; ++i) {
        VkPhysicalDeviceProperties props{};
        vkGetPhysicalDeviceProperties(gpus[i], &props);
        if (i == 0) first_device = props.deviceName;
        uint32_t q_count = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(gpus[i], &q_count, nullptr);
        std::vector<VkQueueFamilyProperties> qs(q_count);
        vkGetPhysicalDeviceQueueFamilyProperties(gpus[i], &q_count, qs.data());
        for (uint32_t q = 0; q < q_count; ++q) {
            VkBool32 present = VK_FALSE;
            if (surface &&
                vkGetPhysicalDeviceSurfaceSupportKHR(gpus[i], q, surface, &present) == VK_SUCCESS &&
                present && (qs[q].queueFlags & VK_QUEUE_GRAPHICS_BIT)) {
                ++presentable;
                break;
            }
        }
    }

    char buf[512];
    std::snprintf(buf, sizeof(buf),
                  "vulkan=ok gpus=%u presentable_queues=%d first_device='%s' surface=%s",
                  gpu_count, presentable, first_device.c_str(),
                  surface ? "android-created" : "not-requested");
    report = buf;

    if (surface) vkDestroySurfaceKHR(instance, surface, nullptr);
    vkDestroyInstance(instance, nullptr);
    return report;
}

// ---------------------------------------------------------------- boot report
//
// Independent milestone verification surface: each line is checkable via
// `adb logcat -s NebbyMoonNative` and the on-screen status view.

std::string BuildReport(const std::string& cxi_path, const std::string& storage_dir) {
    PlatformState& s = State();
    std::lock_guard<std::mutex> lock(s.mutex);
    if (!s.vulkan_probed) {
        s.vulkan_report = ProbeVulkan(s.window);
        s.vulkan_probed = true;
    }
    std::string out;
    out += "nebby-moon android platform layer\n";
    out += s.vulkan_report + "\n";
    out += std::string("lifecycle: window=") + (s.window ? "attached" : "none") +
           " size=" + std::to_string(s.width) + "x" + std::to_string(s.height) +
           (s.paused ? " paused" : " resumed") + "\n";
    out += "storage: app_private=" + (storage_dir.empty() ? "(unset)" : storage_dir) + "\n";

    // Game-content checks: existence/readability only, never redistribution.
    if (cxi_path.empty()) {
        out += "game: cxi=(not configured; dev-only local.dev.json or Import CXI)\n";
    } else {
        FILE* f = std::fopen(cxi_path.c_str(), "rb");
        if (f) {
            std::fclose(f);
            out += "game: cxi readable at configured path (not bundled)\n";
        } else {
            out += "game: cxi NOT readable at configured path\n";
        }
    }

    // Recompiled-game linkage check: full gameplay needs the ARM64 (or
    // x86_64 emulator) librecomp build linked into this process. The
    // desktop x86_64 librecomp.a is not linkable here by construction.
    // The recompiled game exposes the `recomp_abi` symbol (see
    // moon-native/src/main.rs `extern "C" { static recomp_abi }`); a real
    // dlsym probe flips this only when that game object is linked.
    const void* recomp_abi = dlsym(RTLD_DEFAULT, "recomp_abi");
    const bool has_recomp = recomp_abi != nullptr;
    out += std::string("game: recompiled ARM64/x86_64 librecomp linked=") +
           (has_recomp ? "yes" : "no (BLOCKER: regenerate via 3dsrecomp + NDK, see PORT_STATE.md)") +
           "\n";
    out += "game: status=" +
           std::string(has_recomp && !cxi_path.empty()
                           ? "attempt-boot (native Moon path)"
                           : "PLATFORM-SELF-TEST ONLY; Moon gameplay blocked (see PORT_STATE.md)") +
           "\n";
    out += "input: overlay_bits=active hid_contract=runtime/src/platform/{input,gamepad}.rs\n";
    return out;
}

}  // namespace

extern "C" {

// ---- com.nebby.moon.MoonActivity native methods ----

JNIEXPORT jstring JNICALL
Java_com_nebby_moon_MoonActivity_nativeBootReport(JNIEnv* env, jobject /*thiz*/,
                                                  jstring cxi_path, jstring storage_dir) {
    const std::string cxi = JniToString(env, cxi_path);
    const std::string storage = JniToString(env, storage_dir);
    State().cxi_path = cxi;
    State().storage_dir = storage;
    const std::string report = BuildReport(cxi, storage);
    LOGI("boot-report:\n%s", report.c_str());
    return env->NewStringUTF(report.c_str());
}

JNIEXPORT jstring JNICALL
Java_com_nebby_moon_MoonActivity_nativeBoot(JNIEnv* env, jobject /*thiz*/, jstring cxi_path,
                                            jstring storage_dir, jobject surface) {
    PlatformState& s = State();
    const std::string cxi = JniToString(env, cxi_path);
    const std::string storage = JniToString(env, storage_dir);
    {
        std::lock_guard<std::mutex> lock(s.mutex);
        s.cxi_path = cxi;
        s.storage_dir = storage;
        // Re-probe Vulkan now that boot was explicitly requested.
        s.vulkan_probed = false;
    }
    if (surface) {
        ANativeWindow* window = ANativeWindow_fromSurface(env, surface);
        if (window) {
            std::lock_guard<std::mutex> lock(s.mutex);
            if (s.window) ANativeWindow_release(s.window);
            s.window = window;
            s.width = ANativeWindow_getWidth(window);
            s.height = ANativeWindow_getHeight(window);
        }
    }
    const std::string report = BuildReport(cxi, storage);
    LOGI("boot requested cxi_set=%d storage_set=%d\n%s", (int)!cxi.empty(), (int)!storage.empty(),
         report.c_str());
    // NOTE: no fake gameplay. With librecomp absent this returns the blocker
    // report; the caller displays it verbatim.
    return env->NewStringUTF(report.c_str());
}

JNIEXPORT jint JNICALL
Java_com_nebby_moon_MoonActivity_nativeOnSurface(JNIEnv* env, jobject /*thiz*/, jobject surface) {
    ANativeWindow* window = ANativeWindow_fromSurface(env, surface);
    if (!window) {
        LOGE("nativeOnSurface: ANativeWindow_fromSurface failed");
        return -1;
    }
    PlatformState& s = State();
    {
        std::lock_guard<std::mutex> lock(s.mutex);
        if (s.window) ANativeWindow_release(s.window);
        s.window = window;
        s.width = ANativeWindow_getWidth(window);
        s.height = ANativeWindow_getHeight(window);
        s.vulkan_probed = false;  // surface changed: re-probe on next report
    }
    LOGI("surface attached %dx%d", ANativeWindow_getWidth(window), ANativeWindow_getHeight(window));
    return 0;
}

JNIEXPORT jint JNICALL
Java_com_nebby_moon_MoonActivity_nativeOnSurfaceChanged(JNIEnv* /*env*/, jobject /*thiz*/,
                                                       jint width, jint height) {
    PlatformState& s = State();
    std::lock_guard<std::mutex> lock(s.mutex);
    s.width = width;
    s.height = height;
    LOGI("surface changed %dx%d", (int)width, (int)height);
    return 0;
}

JNIEXPORT void JNICALL
Java_com_nebby_moon_MoonActivity_nativeOnSurfaceDestroyed(JNIEnv* /*env*/, jobject /*thiz*/) {
    PlatformState& s = State();
    std::lock_guard<std::mutex> lock(s.mutex);
    if (s.window) {
        ANativeWindow_release(s.window);
        s.window = nullptr;
    }
    s.surface_bound = false;
    LOGI("surface destroyed");
}

JNIEXPORT void JNICALL
Java_com_nebby_moon_MoonActivity_nativeOnPause(JNIEnv* /*env*/, jobject /*thiz*/) {
    State().paused = true;
    LOGI("paused");
}

JNIEXPORT void JNICALL
Java_com_nebby_moon_MoonActivity_nativeOnResume(JNIEnv* /*env*/, jobject /*thiz*/) {
    State().paused = false;
    LOGI("resumed");
}

JNIEXPORT void JNICALL
Java_com_nebby_moon_MoonActivity_nativeSetButtons(JNIEnv* /*env*/, jobject /*thiz*/,
                                                  jint buttons) {
    PlatformState& s = State();
    const uint32_t prev = s.buttons.exchange((uint32_t)buttons);
    const uint32_t edge = ((uint32_t)buttons) & ~prev;
    if (edge) s.pressed.fetch_or(edge);
    if (edge) LOGI("input buttons=%08x edge=%08x", (unsigned)buttons, (unsigned)edge);
}

JNIEXPORT void JNICALL
Java_com_nebby_moon_MoonActivity_nativeShutdown(JNIEnv* /*env*/, jobject /*thiz*/) {
    PlatformState& s = State();
    std::lock_guard<std::mutex> lock(s.mutex);
    if (s.window) {
        ANativeWindow_release(s.window);
        s.window = nullptr;
    }
    LOGI("shutdown");
}

}  // extern "C"
