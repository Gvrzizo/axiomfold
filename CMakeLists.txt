cmake_minimum_required(VERSION 3.21)
project(axiomfold VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(AXIOM_USE_PKG_CONFIG "Resolve SDL2 and GLESv2 via host pkg-config" ON)
option(AXIOM_BUILD_TESTS "Build deterministic CPU unit tests" ON)

if(AXIOM_USE_PKG_CONFIG)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)
    pkg_check_modules(GLESV2 REQUIRED IMPORTED_TARGET glesv2)
    set(AXIOM_SDL2_TARGET PkgConfig::SDL2)
    set(AXIOM_GLES_TARGET PkgConfig::GLESV2)
else()
    if(NOT DEFINED TRIMUI_SYSROOT)
        message(FATAL_ERROR "TRIMUI_SYSROOT must be defined when AXIOM_USE_PKG_CONFIG=OFF")
    endif()
    add_library(trimui_sdl2 UNKNOWN IMPORTED)
    set_target_properties(trimui_sdl2 PROPERTIES
        IMPORTED_LOCATION "${TRIMUI_SYSROOT}/usr/lib/libSDL2.so"
        INTERFACE_INCLUDE_DIRECTORIES "${TRIMUI_SYSROOT}/usr/include/SDL2;${TRIMUI_SYSROOT}/usr/include"
    )
    add_library(trimui_glesv2 UNKNOWN IMPORTED)
    set_target_properties(trimui_glesv2 PROPERTIES
        IMPORTED_LOCATION "${TRIMUI_SYSROOT}/usr/lib/libGLESv2.so"
        INTERFACE_INCLUDE_DIRECTORIES "${TRIMUI_SYSROOT}/usr/include"
    )
    set(AXIOM_SDL2_TARGET trimui_sdl2)
    set(AXIOM_GLES_TARGET trimui_glesv2)
endif()

add_library(axiom_engine STATIC
    engine/math/CayleyKlein.cpp
)
target_include_directories(axiom_engine PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_compile_options(axiom_engine PRIVATE -Wall -Wextra -Wpedantic)

add_executable(axiomfold
    apps/axiom_fold/main.cpp
)
target_compile_options(axiomfold PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(axiomfold PRIVATE
    axiom_engine
    ${AXIOM_SDL2_TARGET}
    ${AXIOM_GLES_TARGET}
)

if(AXIOM_BUILD_TESTS)
    enable_testing()
    add_executable(test_cayley_klein
        tests/test_cayley_klein.cpp
    )
    target_compile_options(test_cayley_klein PRIVATE -Wall -Wextra -Wpedantic)
    target_link_libraries(test_cayley_klein PRIVATE axiom_engine)
    add_test(NAME CayleyKleinInvariants COMMAND test_cayley_klein)
endif()
