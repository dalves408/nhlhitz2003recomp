# The Android app's library, libmain.so (docs/ANDROID.md). Included by linux.cmake, whose sources it shares:
#   cmake -S native -B <build> -DCMAKE_TOOLCHAIN_FILE=<ndk>/build/cmake/android.toolchain.cmake -DANDROID_ABI=arm64-v8a
#         -DANDROID_PLATFORM=android-29 -DHITZ_SDL3_INCLUDE_DIR=... -DHITZ_SDL3_LIBRARY=.../libSDL3.so
# android/build_apk.sh makes the app around it. x86_64 is for the emulator.
set(HITZ_ANDROID_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android")
set(HITZ_ANDROID_SOURCES "${HITZ_ANDROID_DIR}/src/gl_es.c" "${HITZ_ANDROID_DIR}/src/regs.c" "${HITZ_ANDROID_DIR}/src/app.c"
    "${HITZ_ANDROID_DIR}/src/png_sdl.c")
if(HITZ_ANDROID_TEST)   # files/env.txt is read at the start; never in a release
    add_compile_definitions(HITZ_ANDROID_TEST=1)
endif()
list(PREPEND CMAKE_MODULE_PATH "${HITZ_ANDROID_DIR}/cmake")
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
add_compile_options(-fno-stack-protector -fsigned-char)
include_directories(BEFORE "${HITZ_ANDROID_DIR}/include")
add_compile_options("$<$<COMPILE_LANGUAGE:C,CXX>:SHELL:-include ${HITZ_ANDROID_DIR}/include/hitz_bionic.h>")
if(ANDROID_ABI STREQUAL "arm64-v8a")
    add_compile_options(-mtune=cortex-a55)      # small in-order cores need the order; big ones sort it out themselves
endif()
# OpenGL ES under libepoxy's name, and no libpng (SDL reads PNG files)
add_library(hitz_es INTERFACE)
target_include_directories(hitz_es INTERFACE "${HITZ_ANDROID_DIR}/include")
target_link_libraries(hitz_es INTERFACE GLESv3 EGL)
add_library(PkgConfig::EPOXY ALIAS hitz_es)
add_library(hitz_no_png INTERFACE)
add_library(PNG::PNG ALIAS hitz_no_png)

# The build's copy of recomp_types.h: the registers in one block (include/recomp_regs.h) in place of a variable each.
set(_types "${CMAKE_CURRENT_SOURCE_DIR}/src/recomp/gen/recomp_types.h")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_types}")
file(READ "${_types}" _t)
string(REGEX REPLACE "extern RECOMP_TLS [A-Za-z0-9_]+ g_(eax|ebx|seh_ebp|ebp|df|eflags|fp_[a-z_]+|mxcsr|xmm[04]|mm[04])[^;]*;" "" _t "${_t}")
string(FIND "${_t}" "extern RECOMP_TLS uint32_t g_fs_base;" _at)
if(_at EQUAL -1)
    message(FATAL_ERROR "recomp_types.h changed: review the registers in cmake/android.cmake")
endif()
string(REPLACE "#ifndef RECOMP_TYPES_H" "#define RECOMP_GENERATED_CODE\n#include \"recomp_regs.h\"\n#ifndef RECOMP_TYPES_H" _t "${_t}")
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/types/recomp_types.h" CONTENT "${_t}" @ONLY)

# The toolkit's own Direct3D-on-desktop-OpenGL layer: this game does not use it, and it wants the PC's libepoxy.
function(hitz_android_toolkit)
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/no_d3d8.c" "int hitz_no_d3d8;\n")
    set_property(TARGET xbox_d3d8 PROPERTY SOURCES "${CMAKE_CURRENT_BINARY_DIR}/no_d3d8.c")
    set_property(TARGET xbox_d3d8 PROPERTY LINK_LIBRARIES platform SDL2::SDL2)
    set_property(TARGET xbox_d3d8 PROPERTY INTERFACE_LINK_LIBRARIES platform SDL2::SDL2)
    set_property(TARGET xbox_d3d8 PROPERTY INCLUDE_DIRECTORIES "")
endfunction()

function(hitz_android_target target)
    set_target_properties(${target} PROPERTIES OUTPUT_NAME main)
    target_include_directories(${target} PRIVATE "${HITZ_ANDROID_DIR}/include")
    # generated code: the copy first, whose guard then keeps the original out
    get_target_property(_s ${target} SOURCES)
    foreach(f IN LISTS _s)
        if(NOT f MATCHES "recomp_manual[.]c$" AND f MATCHES "recomp_[0-9a-z]+[.]c$|/wrapped/|recomp/gen/")
            set_property(SOURCE "${f}" APPEND PROPERTY COMPILE_OPTIONS -include "${CMAKE_CURRENT_BINARY_DIR}/types/recomp_types.h")
        endif()
    endforeach()
    target_link_libraries(${target} PRIVATE log android)
    target_link_options(${target} PRIVATE -Wl,-z,max-page-size=16384 -Wl,-Bsymbolic -Wl,--no-undefined)
endfunction()
