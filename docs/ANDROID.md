# Android

Work in progress. Android 10 or later, 64-bit ARM (x86_64 is built for the emulator), OpenGL ES 3.2, or 3.1 with
`GL_EXT_texture_buffer`. The app shares the Linux player's sources; what differs is in `native/android`.

## Build

On Linux or WSL with the Android NDK r27, SDK platform 34, build-tools 34.0.0, a JDK, CMake, Ninja and the SDL3 source.
Run `scripts/prepare.py` first, as for the other systems, and build SDL3 for each ABI.

    cmake -S native -B build-arm64 -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_TOOLCHAIN_FILE=$ANDROID_NDK/build/cmake/android.toolchain.cmake \
      -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-29 \
      -DHITZ_SDL3_INCLUDE_DIR=<SDL3>/include -DHITZ_SDL3_LIBRARY=<libSDL3.so>
    ninja -C build-arm64 nhl_hitz_2003_recomp
    HITZ_APK_WORK=<work folder> SDL3_SOURCE=<SDL3> native/android/build_apk.sh out.apk \
      arm64-v8a=build-arm64:<libSDL3.so>

`-DHITZ_ANDROID_TEST=ON` reads switches (`NAME=value` lines) from `files/env.txt`. `RECOMP_GPUVS_VERIFY=1` compares the
phone's vertex results with the processor's.

## Use

The first start asks for the disc image and copies its files into the app's folder. The Back button opens the settings.
Saves and `logs/play.log` are in `Android/data/org.nhlhitz2003.recomp/files/data`.
