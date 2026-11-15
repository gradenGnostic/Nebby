#!/usr/bin/env python3
"""Build audited CTR C++ services with libnx, without modifying donor sources."""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import urllib.request

ROOT = Path(__file__).resolve().parents[2]
BUILD = ROOT / "build/switch/services"
DONOR = ROOT / "workspace/tools/external/triaevum/tools/oot3d/source_native_runtime"
STAGE = ROOT / "workspace/static-recomp-work/nativeization/stage1-gsp"
JSON_REV = "9cca280a4d0ccf0c08f47a99aa71d1b0e52f8d03"
JSON_HASH = "9bea4c8066ef4a1c206b2be5a36302f8926f7fdc6087af5d20b417d0cf103ea6"


def sha(data):
    return hashlib.sha256(data).hexdigest()


def transform(path, expected, operation, description):
    raw = path.read_bytes()
    if sha(raw) != expected:
        raise RuntimeError(f"Audited source changed: {path}; review transformation before updating hash")
    result = ("// Generated Switch-only adaptation; donor remains unmodified.\n"
              f"// {description}\n" + operation(raw.decode())).encode()
    output = BUILD / "generated" / path.name
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_bytes(result)
    return {"source": str(path.relative_to(ROOT)), "source_sha256": expected,
            "generated": str(output.relative_to(ROOT)), "generated_sha256": sha(result),
            "transformation": description}


def mapped_only(text):
    platform = "#ifdef _WIN32\n#include <windows.h>\n#else\n#include <sys/mman.h>\n#endif"
    assert text.count(platform) == 1
    marker = "DirectMappedGuestAddressSpace::~DirectMappedGuestAddressSpace()"
    assert text.count(marker) == 1
    return text.split(marker)[0].replace(platform, "// No OS virtual-memory API used by MappedGuestAddressSpace.") + "} // namespace Oot3dSourceRuntime\n"


def switch_entropy(text):
    old = "#include <bcrypt.h>\n#else\n#include <sys/random.h>"
    assert text.count(old) == 1
    text = text.replace(old, "#include <bcrypt.h>\n#elif defined(__SWITCH__)\n#include <switch.h>\n#else\n#include <sys/random.h>")
    old = "#elif defined(__ANDROID__) && __ANDROID_API__ < 28"
    assert text.count(old) == 1
    return text.replace(old, "#elif defined(__SWITCH__)\n            randomGet(bytes.data(),bytes.size());\n            return true;\n" + old)


def owned_router(text):
    for statement in ("unmapped = direct->Unmap(address0, size);",
                      'mapped = direct->MapZeroed(address0, size, access, "svcControlMemory");'):
        branch = "        else if (auto* direct = dynamic_cast<DirectMappedGuestAddressSpace*>(&memory))\n            " + statement + "\n"
        assert text.count(branch) == 1
        text = text.replace(branch, "")
    start = text.index("CtrResult CtrIpcRouter::CreateThread(")
    body = text.index("{", start)
    end = text.index("\n}", body)
    # Moon's Rust AOT scheduler owns guest threads. Donor native-stack execution
    # requires direct host-address mappings and is explicitly unsupported here.
    return text[:body + 1] + "\n    // Unsupported donor native-stack execution on Switch; Moon owns scheduling.\n    return UnhandledResult;" + text[end:]


def switch_canonical(text):
    """libstdc++ weakly_canonical uses realpath, unsupported for sdmc: paths."""
    assert text.count("std::filesystem::weakly_canonical(") == 3
    marker = '#include "triaevum/rooted_filesystem_backend.h"'
    assert text.count(marker) == 1
    helper = (marker + "\n\n"
        "// Horizon devoptab paths (sdmc:) are already absolute; libstdc++'s\n"
        "// weakly_canonical relies on realpath, which is unavailable there.\n"
        "#ifdef __SWITCH__\n"
        "#define NEBBY_WEAKLY_CANONICAL(p, ec) ((ec).clear(), std::filesystem::path(p))\n"
        "#else\n"
        "#define NEBBY_WEAKLY_CANONICAL(p, ec) std::filesystem::weakly_canonical(p, ec)\n"
        "#endif\n")
    text = text.replace(marker, helper, 1)
    return text.replace("std::filesystem::weakly_canonical(", "NEBBY_WEAKLY_CANONICAL(")


def gsp_trigger_trace(text):
    """Insert stage tracing into CtrGspService::TriggerCommandQueue failures."""
    marker = "bool CtrGspService::TriggerCommandQueue() {"
    assert text.count(marker) == 1, "donor trigger function changed"
    helper = """
static void NebbyTriggerTrace(const char *what, unsigned a, unsigned b) {
#ifdef __SWITCH__
    // Successful submissions are a hot path: do not open/close an SD file
    // per queue command in the performance build. Failure-stage logs remain.
    static const bool performance = std::getenv("NEBBY_MOON_PERFORMANCE") != nullptr;
    static const bool trace = std::getenv("NEBBY_SWITCH_TRACE_GSP") != nullptr;
    if (performance && !trace && std::strcmp(what, "submit") == 0) return;
    if (FILE *file = std::fopen("sdmc:/switch/nebby/logs/gsp-trigger.log", "a")) {
        std::fprintf(file, "%s a=%u b=%u\\n", what, a, b);
        std::fclose(file);
    }
#else
    (void)what; (void)a; (void)b;
#endif
}
"""
    text = "#include <cstdlib>\n#include <cstring>\n" + text.replace(marker, helper + "\n" + marker, 1)
    start = text.index(marker)
    end = text.index("\n}", start)
    body = text[start:end]
    stages = 0
    out = []
    index = 0
    while True:
        found = body.find("return false;", index)
        if found < 0:
            out.append(body[index:])
            break
        out.append(body[index:found])
        stages += 1
        out.append(f'{{ NebbyTriggerTrace("stage{stages}", 0, 0); return false; }}')
        index = found + len("return false;")
    result = text[:start] + "".join(out) + text[end:]
    submit = "if (!mBackend->SubmitCommand(command, list))"
    assert result.count(submit) == 1
    return result.replace(submit, "NebbyTriggerTrace(\"submit\", command.Control, command.Parameters[1]);\n        " + submit)


def main():
    BUILD.mkdir(parents=True, exist_ok=True)
    logs = ROOT / "build/switch/logs"
    logs.mkdir(parents=True, exist_ok=True)
    # Keep the SDK alias: devkitPro's specs flags require a space-free path.
    sdk = Path(os.environ.get("NEBBY_SWITCH_SDK", "/tmp/opencode/nebby-devkitpro")).absolute()
    env = dict(os.environ, DEVKITPRO=str(sdk), DEVKITA64=str(sdk / "devkitA64"))
    env["PATH"] = str(sdk / "devkitA64/bin") + ":" + str(sdk / "tools/bin") + ":" + env["PATH"]
    manifest = [transform(DONOR / "oot3d_guest_address_space.cpp",
                         "3f031b400ec1893dacd5e2c0102ffec8e77694bfcaaa31641e66c0f44eb5bd93",
                         mapped_only, "Retain RangeEnd and all Mapped methods; omit unused desktop DirectMapped implementation and OS headers."),
                transform(ROOT / "workspace/tools/external/triaevum/runtime/triaevum_module/src/rooted_filesystem_backend.cpp",
                          "1b535ead444a6b4cfd22caa4c43bc3101557a18d4a101d0e46f0213d48246422",
                          switch_canonical, "Horizon-safe path normalization without realpath"),
                transform(DONOR / "oot3d_ctr_gsp_service.cpp",
                          "b8608b4258f19b7b17cb2a223a1b764fd07b812cf8ffa8f38d72dab706f9020f", gsp_trigger_trace, "Horizon GSP trigger stage tracing"),
                transform(STAGE / "ctr_native_gsp.cpp",
                          "9b731aedfe6713ec79f98b2c087d592e8d523062d2a3542f3e409199299b899f",
                          switch_entropy, "Use libnx switch.h/randomGet on __SWITCH__; all other service code unchanged."),
                transform(DONOR / "oot3d_ctr_ipc_router.cpp",
                          "65174352d349483ae5c228a3cd0a06be062af3104edc488d81848673afad8a33",
                          owned_router, "Omit DirectMapped branches; preserve owned-memory operations and return UnhandledResult for unsupported donor native-stack CreateThread (Moon schedules in Rust).")]
    json_header = BUILD / "deps/nlohmann/json.hpp"
    json_header.parent.mkdir(parents=True, exist_ok=True)
    candidates = [json_header, ROOT / "build/switch/pica/_deps/json-src/single_include/nlohmann/json.hpp"]
    data = next((p.read_bytes() for p in candidates if p.exists() and sha(p.read_bytes()) == JSON_HASH), None)
    if data is None:
        url = f"https://raw.githubusercontent.com/nlohmann/json/{JSON_REV}/single_include/nlohmann/json.hpp"
        data = urllib.request.urlopen(url, timeout=60).read()
    if sha(data) != JSON_HASH:
        raise RuntimeError("Pinned nlohmann JSON hash mismatch")
    json_header.write_bytes(data)
    fwd_hash = "5cefbba751baf5243033fd894c70be9b37103d64b3d3a959e4173197d71137b9"
    fwd = json_header.with_name("json_fwd.hpp")
    candidates = [fwd, ROOT / "build/switch/pica/_deps/json-src/single_include/nlohmann/json_fwd.hpp"]
    data = next((p.read_bytes() for p in candidates if p.exists() and sha(p.read_bytes()) == fwd_hash), None)
    if data is None:
        data = urllib.request.urlopen(f"https://raw.githubusercontent.com/nlohmann/json/{JSON_REV}/single_include/nlohmann/json_fwd.hpp", timeout=60).read()
    if sha(data) != fwd_hash:
        raise RuntimeError("Pinned nlohmann JSON forward header hash mismatch")
    fwd.write_bytes(data)
    (BUILD / "transformations.json").write_text(json.dumps({"transformations": manifest, "json_revision": JSON_REV, "json_sha256": JSON_HASH}, indent=2) + "\n")
    with (logs / "services-build.log").open("w") as log:
        def run(args, output=None):
            print("+", " ".join(map(str, args)), flush=True)
            log.write("+ " + " ".join(map(str, args)) + "\n")
            log.flush()
            result = subprocess.run(list(map(str, args)), env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
            log.write(result.stdout)
            log.flush()
            if output:
                (BUILD / output).write_text(result.stdout)
            else:
                print(result.stdout, end="", flush=True)
            if result.returncode:
                raise RuntimeError(f"Command failed ({result.returncode}); see {log.name}")
        run(["cmake", "-S", ROOT / "platform/switch/services", "-B", BUILD, "-G", "Ninja",
             f"-DCMAKE_TOOLCHAIN_FILE={sdk}/cmake/Switch.cmake", "-DCMAKE_BUILD_TYPE=Release"])
        run(["cmake", "--build", BUILD, "--parallel", "1"])
        nm = sdk / "devkitA64/bin/aarch64-none-elf-nm"
        archives = [BUILD / f"libctr_native_{name}.a" for name in ("gsp", "memory", "filesystem")]
        for archive in archives:
            run([nm, "-C", "--defined-only", archive], archive.stem + "-defined.txt")
            run([nm, "-C", "-u", archive], archive.stem + "-undefined.txt")
        run([sdk / "devkitA64/bin/aarch64-none-elf-ld", "-r", "--whole-archive", *archives,
             "--no-whole-archive", "-o", BUILD / "services-combined.o"])
        run([nm, "-C", "-u", BUILD / "services-combined.o"], "external-symbols.txt")
        run([nm, "-C", "-u", BUILD / "nebby_services_link_smoke.elf"], "final-undefined-symbols.txt")
        if (BUILD / "final-undefined-symbols.txt").stat().st_size:
            raise RuntimeError("Final executable has unresolved symbols")
        run([nm, "-C", "--defined-only", BUILD / "nebby_services_link_smoke.elf"], "final-defined-symbols.txt")
    print("Built three real static archives and final libnx link probe; execution not performed.")


if __name__ == "__main__":
    try:
        main()
    except Exception as error:
        print(f"services-build: {error}", file=sys.stderr)
        sys.exit(1)
