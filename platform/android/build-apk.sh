#!/usr/bin/env bash
# Assemble the debug APK.
#
# AGP does not track our out-of-tree native inputs (engine/game staticlibs
# change without any in-project file changing), so wipe the CMake
# intermediates first to force a genuine reconfigure + relink every time.
# Without this, installs silently keep the previous native libraries.
set -euo pipefail
HERE="$(dirname "$0")"
rm -rf "$HERE/app/.cxx" "$HERE/app/build/intermediates/cxx"
export JAVA_HOME="${JAVA_HOME:-/usr/lib/jvm/default}"
export ANDROID_HOME="${ANDROID_HOME:-/opt/android-sdk}"
/opt/gradle/gradle-8.10/bin/gradle -p "$HERE" :app:assembleDebug --console=plain "$@"
ls -la "$HERE/app/build/outputs/apk/debug/app-debug.apk"
