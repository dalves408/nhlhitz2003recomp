#!/bin/bash
# The Android app without Gradle, on Linux or WSL, from libmain.so built with cmake/android.cmake.
#   android/build_apk.sh <output.apk> <abi>=<build folder>:<libSDL3.so> ...
# Wants ANDROID_NDK, ANDROID_SDK (platforms/android-34, build-tools/34.0.0), a JDK and SDL3_SOURCE (its Java part).
# HITZ_KEYSTORE signs, with its password in HITZ_KEYSTORE_PASS; without one a debug key is made in the work folder
# (HITZ_APK_WORK). Android updates an app only from the same key. HITZ_DEBUGGABLE=1 makes a test app.
set -e
SRC=$(cd "$(dirname "$0")/.." && pwd); OUT=$1; shift
NDK=${ANDROID_NDK:-/opt/android-ndk-r27c}; SDK=${ANDROID_SDK:-/opt/android-sdk}
O=${HITZ_APK_WORK:?set HITZ_APK_WORK to a work folder}
BT=$SDK/build-tools/34.0.0; JAR=$SDK/platforms/android-34/android.jar
STRIP=$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-strip
KEY=${HITZ_KEYSTORE:-$O/debug.keystore}; export HITZ_KEYSTORE_PASS=${HITZ_KEYSTORE_PASS:-android}
mkdir -p "$O"; rm -rf "$O/stage" "$O/classes"; mkdir -p "$O/stage/assets/app" "$O/classes"
for a in "$@"; do
    abi=${a%%=*}; r=${a#*=}; mkdir -p "$O/stage/lib/$abi"
    "$STRIP" --strip-unneeded -o "$O/stage/lib/$abi/libmain.so" "${r%%:*}/libmain.so"
    "$STRIP" --strip-unneeded -o "$O/stage/lib/$abi/libSDL3.so" "${r#*:}"
done
cp -r "$SRC/src/shaders" "$O/stage/assets/app/shaders"
cp -r "$SRC/ui/art" "$O/stage/assets/app/art"
cp -r "$SRC/borders" "$O/stage/assets/app/borders"
"$BT/aapt2" compile --dir "$SRC/android/res" -o "$O/res.zip"
"$BT/aapt2" link ${HITZ_DEBUGGABLE:+--debug-mode} -I "$JAR" --manifest "$SRC/android/AndroidManifest.xml" -o "$O/base.apk" "$O/res.zip" --auto-add-overlay
find "${SDL3_SOURCE:?}/android-project/app/src/main/java" "$SRC/android/java" -name '*.java' > "$O/java.txt"
javac -nowarn --release 11 -cp "$JAR" -d "$O/classes" @"$O/java.txt" 2> "$O/javac.log" || { cat "$O/javac.log"; exit 1; }
find "$O/classes" -name '*.class' -print0 | xargs -0 "$BT/d8" --release --min-api 29 --lib "$JAR" --output "$O/stage"
python3 - "$O" <<'PY'
import os, shutil, sys, zipfile
o = sys.argv[1]
shutil.copy(o + "/base.apk", o + "/unsigned.apk")
with zipfile.ZipFile(o + "/unsigned.apk", "a", zipfile.ZIP_DEFLATED) as z:
    for d, _, files in os.walk(o + "/stage"):
        for f in sorted(files):
            z.write(os.path.join(d, f), os.path.relpath(os.path.join(d, f), o + "/stage"))
PY
"$BT/zipalign" -p -f 4 "$O/unsigned.apk" "$O/aligned.apk"
[ -f "$KEY" ] || keytool -genkeypair -keystore "$KEY" -storepass:env HITZ_KEYSTORE_PASS -alias hitz -keyalg RSA -keysize 2048 -validity 10000 -dname "CN=NHL Hitz 20-03 Recomp test" > /dev/null 2>&1
"$BT/apksigner" sign --ks "$KEY" --ks-pass env:HITZ_KEYSTORE_PASS --out "$OUT" "$O/aligned.apk"
"$BT/apksigner" verify "$OUT"; ls -la "$OUT"
