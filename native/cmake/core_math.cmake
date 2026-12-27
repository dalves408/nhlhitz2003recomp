# CORE-MATH for the recompiled game (src/exact_math.h): the same results on Windows, Linux and, later, ARM.
# hitz_use_exact_math(<target> <guest sources...>), after any other COMPILE_OPTIONS on those sources.
set(HITZ_CM_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/core-math")
set(HITZ_CM_SOURCES sin/sin.c cos/cos.c tan/tan.c atan2/atan2.c log2/log2.c exp2/exp2.c det_fma.c)
if(MSVC)
    # cl has no __int128: Visual Studio's own clang-cl compiles these few files, and cl links them
    # (/MT: no import markers, so they link with both the shared C runtime and the release player's static one)
    get_filename_component(_cm_cl_dir "${CMAKE_C_COMPILER}" DIRECTORY)
    find_program(HITZ_CLANG_CL clang-cl HINTS "${_cm_cl_dir}/../../../../../Llvm/x64/bin" "$ENV{ProgramFiles}/LLVM/bin")
    if(NOT HITZ_CLANG_CL)
        message(FATAL_ERROR "clang-cl not found: add \"C++ Clang Compiler for Windows\" in the Visual Studio Installer")
    endif()
    set(HITZ_CM_OBJECTS)
    file(GLOB _cm_headers CONFIGURE_DEPENDS "${HITZ_CM_DIR}/*.h" "${HITZ_CM_DIR}/*/*.h")
    foreach(_f IN LISTS HITZ_CM_SOURCES)
        get_filename_component(_n "${_f}" NAME_WE)
        set(_o "${CMAKE_CURRENT_BINARY_DIR}/core-math/cm_${_n}.obj")
        add_custom_command(OUTPUT "${_o}"
            COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/core-math"
            COMMAND "${HITZ_CLANG_CL}" --target=x86_64-pc-windows-msvc /nologo /c /O2 /MT /Zl -w /clang:-ffp-contract=off
                    "/I${HITZ_CM_DIR}" "/FI${HITZ_CM_DIR}/cm_config.h" "/Fo${_o}" "${HITZ_CM_DIR}/${_f}"
            DEPENDS "${HITZ_CM_DIR}/${_f}" ${_cm_headers} COMMENT "CORE-MATH ${_n}" VERBATIM)
        list(APPEND HITZ_CM_OBJECTS "${_o}")
    endforeach()
    set_source_files_properties(${HITZ_CM_OBJECTS} PROPERTIES EXTERNAL_OBJECT TRUE GENERATED TRUE)
else()
    list(TRANSFORM HITZ_CM_SOURCES PREPEND "${HITZ_CM_DIR}/" OUTPUT_VARIABLE _cm_files)
    add_library(hitz_core_math STATIC ${_cm_files})
    target_include_directories(hitz_core_math PRIVATE "${HITZ_CM_DIR}")
    target_compile_options(hitz_core_math PRIVATE -O2 -w -ffp-contract=off "SHELL:-include \"${HITZ_CM_DIR}/cm_config.h\"")
endif()

function(hitz_use_exact_math target)
    set(_h "${CMAKE_CURRENT_SOURCE_DIR}/src/exact_math.h")
    if(MSVC)
        target_sources(${target} PRIVATE ${HITZ_CM_OBJECTS})
        set_property(SOURCE ${ARGN} APPEND PROPERTY COMPILE_OPTIONS "/FI${_h}")
    else()
        target_link_libraries(${target} PRIVATE hitz_core_math)
        set_property(SOURCE ${ARGN} APPEND PROPERTY COMPILE_OPTIONS -include "${_h}" -ffp-contract=off)
    endif()
    set_property(SOURCE ${ARGN} APPEND PROPERTY OBJECT_DEPENDS "${_h}")
endfunction()
