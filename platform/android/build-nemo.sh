#!/usr/bin/env bash
# Build the canonical Nemo runtime as an Android SDL3 shared library.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
NDK="${ANDROID_NDK_HOME:-/opt/android-sdk/ndk/29.0.14206865}"
ABI=arm64-v8a
BUILD="$HERE/_deps/nemo-build-$ABI"
SDL="$HERE/_deps/nemo-sdl3"
ARCHIVE="$HERE/_deps/nemo-downloads/SDL-release-3.4.8.tar.gz"
if [ ! -f "$SDL/include/SDL3/SDL.h" ]; then
    mkdir -p "$(dirname "$ARCHIVE")" "$SDL"
    curl -fL --retry 3 https://codeload.github.com/libsdl-org/SDL/tar.gz/refs/tags/release-3.4.8 -o "$ARCHIVE"
    echo "df5a323af7ac366661a3c0e887969c72584d232f3cc211419d59b0487b620b6b2859d4549c9e8df002ee489290062e466fcfddf7edc0872a37b1f2845e81c0f3  $ARCHIVE" | sha512sum -c -
    tar -xf "$ARCHIVE" -C "$SDL" --strip-components=1
    # SDL2 and SDL3 ship identical Java package names; keep Moon's host intact.
    python3 - "$SDL" <<'PY'
import pathlib, sys
for p in pathlib.Path(sys.argv[1]).rglob('*'):
    if p.suffix in ('.c', '.h', '.cpp', '.java'):
        s = p.read_text()
        for a,b in [('org_libsdl_app','com_nebby_nemo_sdl'),('org/libsdl/app','com/nebby/nemo/sdl'),('org.libsdl.app','com.nebby.nemo.sdl')]:
            s = s.replace(a,b)
        p.write_text(s)
PY
    mkdir -p "$SDL/android-project/app/src/main/java/com/nebby/nemo/sdl"
    mv "$SDL"/android-project/app/src/main/java/org/libsdl/app/*.java "$SDL/android-project/app/src/main/java/com/nebby/nemo/sdl/"
fi
GENERATED="${NEMO_RECOMP_DIR:-$ROOT/data/builds/nemo/01008F6008C5E000/generated-6ac19f340bc362be}"
cmake -S "$ROOT/runtimes/nemo/source/external/suyu" -B "$BUILD" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$NDK/build/cmake/android.toolchain.cmake" \
    -DANDROID_ABI="$ABI" -DANDROID_PLATFORM=android-30 -DANDROID_STL=c++_shared \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_PROJECT_suyu_INCLUDE="$HERE/nemo/compose.cmake" \
    -DCPM_SOURCE_CACHE="$ROOT/runtimes/nemo/source/external/deps/cpm" \
    -DNEMO_RECOMP_DIR="$GENERATED" -DNEMO_AOT_MODULES=rtld -DRECOMP_JOBS=2
cmake --build "$BUILD" --target nemo --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-4}"
python3 "$HERE/nemo/stage-libs.py" "$ROOT" "$BUILD" "$NDK"
