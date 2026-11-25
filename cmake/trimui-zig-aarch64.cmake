set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)
set(CMAKE_SKIP_RPATH TRUE)
set(CMAKE_LINK_DEPENDS_USE_LINKER FALSE)

get_filename_component(AXIOM_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)

if(WIN32)
    set(ZIG_EXE_NAME "zig.exe")
else()
    set(ZIG_EXE_NAME "zig")
endif()

set(ZIG_BIN "${AXIOM_ROOT}/toolchains/zig-0.14.1/${ZIG_EXE_NAME}" CACHE FILEPATH "Pinned Zig 0.14.1 binary")
if(NOT EXISTS "${ZIG_BIN}")
    message(FATAL_ERROR
        "Pinned Zig 0.14.1 not found at: ${ZIG_BIN}\n"
        "Run `python3 scripts/setup-toolchain.py` first to bootstrap the toolchain and sysroot.")
endif()

if(NOT DEFINED TRIMUI_SYSROOT)
    set(TRIMUI_SYSROOT "${AXIOM_ROOT}/sysroots/tg4040-device" CACHE PATH "TrimUI Brick Pro (TG4040) sysroot")
endif()
if(NOT EXISTS "${TRIMUI_SYSROOT}/usr/include/SDL2/SDL.h" OR NOT EXISTS "${TRIMUI_SYSROOT}/usr/lib/libGLESv2.so")
    message(FATAL_ERROR
        "TG4040 sysroot not initialized at: ${TRIMUI_SYSROOT}\n"
        "Run `python3 scripts/setup-toolchain.py` first.")
endif()

set(CMAKE_C_COMPILER "${AXIOM_ROOT}/cmake/zig-cc.sh")
set(CMAKE_CXX_COMPILER "${AXIOM_ROOT}/cmake/zig-cxx.sh")
set(CMAKE_AR "${AXIOM_ROOT}/cmake/zig-ar.sh" CACHE FILEPATH "" FORCE)
set(CMAKE_RANLIB "${AXIOM_ROOT}/cmake/zig-ranlib.sh" CACHE FILEPATH "" FORCE)

set(CMAKE_FIND_ROOT_PATH "${TRIMUI_SYSROOT}/usr")
set(CMAKE_PREFIX_PATH "${TRIMUI_SYSROOT}/usr")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

set(CMAKE_C_FLAGS_INIT "-mcpu=cortex_a53 -isystem ${TRIMUI_SYSROOT}/usr/include -isystem ${TRIMUI_SYSROOT}/usr/include/SDL2 -fno-sanitize=all")
set(CMAKE_CXX_FLAGS_INIT "-mcpu=cortex_a53 -isystem ${TRIMUI_SYSROOT}/usr/include -isystem ${TRIMUI_SYSROOT}/usr/include/SDL2 -fno-sanitize=all")
set(CMAKE_EXE_LINKER_FLAGS_INIT "-L${TRIMUI_SYSROOT}/usr/lib")
