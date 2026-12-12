# SPDX-License-Identifier: GPL-3.0-or-later
# Android native library, built per ABI by build.sh with the NDK's
# toolchain file: libxfiles.so, the engine and
# src/platform/android/plat_android.c (NativeActivity, ANativeWindow,
# AAudio) with the NDK's android_native_app_glue.

cmake_minimum_required(VERSION 3.16)
project(xfiles_android C)

set(SRC ${CMAKE_CURRENT_SOURCE_DIR}/../../src)
file(GLOB ENGINE_SRCS
    ${SRC}/core/*.c ${SRC}/media/*.c ${SRC}/data/*.c ${SRC}/audio/*.c
    ${SRC}/gfx/*.c ${SRC}/games/xfiles/vc/*.c ${SRC}/games/*.c ${SRC}/games/*/*.c ${SRC}/main.c)

set(GLUE ${ANDROID_NDK}/sources/android/native_app_glue)
add_library(xfiles SHARED ${ENGINE_SRCS} ${SRC}/platform/android/plat_android.c
            ${GLUE}/android_native_app_glue.c)
set_property(TARGET xfiles PROPERTY C_STANDARD 99)
target_include_directories(xfiles PRIVATE ${SRC} ${SRC}/core ${GLUE})
target_compile_definitions(xfiles PRIVATE _DEFAULT_SOURCE)
# android_main calls main.c's main under this name.
set_source_files_properties(${SRC}/main.c PROPERTIES COMPILE_DEFINITIONS main=xf_main)
# char is unsigned on ARM; the engine is written for signed char.
target_compile_options(xfiles PRIVATE -O2 -fsigned-char -Wall -Wno-unused-parameter)
# The glue's entry point is only reached from the system, by name.
target_link_options(xfiles PRIVATE -u ANativeActivity_onCreate)
target_link_libraries(xfiles PRIVATE android aaudio log m)
