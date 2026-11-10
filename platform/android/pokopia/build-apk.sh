#!/usr/bin/env bash
# Assemble existing Nebby app with the staged Pokopia library; no new launcher.
set -euo pipefail
nebby_root="$(cd "$(dirname "$0")/../../.." && pwd)"
export JAVA_HOME="${JAVA_HOME:-/usr/lib/jvm/java-17-openjdk}"
export ANDROID_HOME="${ANDROID_HOME:-/opt/android-sdk}"
/opt/gradle/gradle-8.10/bin/gradle -p "$nebby_root/platform/android" --offline --max-workers=2 \
 -Pandroid.injected.build.abi=arm64-v8a :app:assembleDebug --console=plain
# Injected ABI builds use intermediates/apk; outputs/apk may be an older APK.
apk="$nebby_root/platform/android/app/build/intermediates/apk/debug/app-debug.apk"
unzip -l "$apk" | awk '/lib\/arm64-v8a\/libpokopia.so/ {found=1} END {exit !found}'
printf 'POKOPIA_APK=%s\n' "$apk"
