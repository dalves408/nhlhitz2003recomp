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

The first start asks for the disc image and copies its files into the app's folder. The gear or the Back button opens the settings;
with a controller in use, touch the screen to see the gear.
Saves and `logs/play.log` are in `Android/data/org.nhlhitz2003.recomp/files/data`.

The picture is drawn at the screen's own resolution and fills it (Render Scale "Screen", Picture "Whole screen"). Locked
shapes, borders and button icons are in the settings, as on the other systems; `borders/README.txt` tells how to make a
border. Touch has the whole pad: FIRE is White, HELP is Black
(gone while a match is played). In pictures wider than 4:3 the score panels and turbo meters sit at the screen's edges.

## Speed

With four fast processor cores or more, OpenGL runs on a thread of its own (`RECOMP_GFX_THREAD=0/1` in `env.txt` chooses).
Code that runs there (`gl_backend.c`, `gl_thread.inc`, the texture decoder) must not read the executor's state.

On a mid-range phone (Snapdragon 6 Gen 1, Adreno 710, 2400x1080, 60 Hz) a minute of a match averaged 58 to 59 pictures a
second; 3 to 7% of the pictures took longer than 20 ms, 0.1 to 0.35% longer than 25 ms.

On a mid-range tablet (Helio G99, Mali-G57 MC2, 1920x1200), nine and a half minutes in and around a match averaged 48
pictures a second. About a quarter of the seconds reached 55 or more, 3% fell below 30. A lower Render Scale is the first
thing to try on a slow device.
