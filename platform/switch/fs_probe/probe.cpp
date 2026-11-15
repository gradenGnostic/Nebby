// Isolate which C++ filesystem operation blocks under libnx/newlib.
#include <switch.h>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <string>
#include <system_error>

static void logl(const char *text) {
    char line[512];
    int n = std::snprintf(line, sizeof(line), "%s\n", text);
    svcOutputDebugString(line, (size_t)n);
}
int main(void) {
    consoleInit(NULL);
    logl("FS_PROBE start");
    std::error_code ec;
    logl("FS_PROBE is_regular_file enter");
    bool reg = std::filesystem::is_regular_file("sdmc:/switch/nebby/pokemon_moon/game.cxi", ec);
    logl(reg ? "FS_PROBE is_regular_file ok" : "FS_PROBE is_regular_file false");
    ec.clear();
    logl("FS_PROBE weakly_canonical enter");
    auto canon = std::filesystem::weakly_canonical("sdmc:/switch/nebby/pokemon_moon/game.cxi", ec);
    logl(ec ? "FS_PROBE weakly_canonical error" : "FS_PROBE weakly_canonical ok");
    ec.clear();
    logl("FS_PROBE create_directories enter");
    std::filesystem::create_directories("sdmc:/switch/nebby/pokemon_moon/save", ec);
    logl(ec ? "FS_PROBE create_directories error" : "FS_PROBE create_directories ok");
    ec.clear();
    std::string root = "sdmc:/switch/nebby/pokemon_moon/save";
    logl("FS_PROBE canonical_root enter");
    auto rootCanon = std::filesystem::weakly_canonical(root, ec);
    logl(ec ? "FS_PROBE canonical_root error" : "FS_PROBE canonical_root ok");
    logl("FS_PROBE mutex enter");
    static std::mutex m;
    { std::scoped_lock lock(m); }
    logl("FS_PROBE mutex ok");
    logl("FS_PROBE ALL DONE");
    for (unsigned i = 0; i < 40 && appletMainLoop(); ++i) svcSleepThread(20000000);
    consoleExit(NULL);
    return 0;
}
