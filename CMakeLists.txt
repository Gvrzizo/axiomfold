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

# Use the same shader sources in installed assets and in the no-assets fallback.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    assets/shaders/lit_manifold.vert assets/shaders/lit_manifold.frag)
file(READ assets/shaders/lit_manifold.vert LIT_VERTEX)
file(READ assets/shaders/lit_manifold.frag LIT_FRAGMENT)
configure_file(engine/render/LitShaders.h.in generated/LitShaders.h @ONLY)

# The print study is also runnable directly from the executable.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    assets/shaders/print.vert assets/shaders/print.frag
    assets/shaders/plate.vert assets/shaders/plate.frag)
file(READ assets/shaders/print.vert PRINT_VERTEX)
file(READ assets/shaders/print.frag PRINT_FRAGMENT)
file(READ assets/shaders/plate.vert PLATE_VERTEX)
file(READ assets/shaders/plate.frag PLATE_FRAGMENT)
configure_file(engine/render/PrintShaders.h.in generated/PrintShaders.h @ONLY)

add_library(axiom_engine STATIC
    engine/platform/Platform.cpp
    engine/platform/Resonance.cpp
    engine/math/CayleyKlein.cpp
    engine/math/LinearAlgebra.cpp
    engine/geometry/MeshData.cpp
    engine/geometry/Primitives.cpp
    engine/geometry/ArchBuilder.cpp
    engine/io/ObjCodec.cpp
    engine/io/Screenshot.cpp
    engine/world/WorldState.cpp
    engine/spatial/GeodesicRay.cpp
    engine/spatial/PortalSweep.cpp
    engine/render/PortalPass.cpp
    engine/render/GlesRenderer.cpp
)
target_include_directories(axiom_engine PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated
)
target_compile_options(axiom_engine PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(axiom_engine PRIVATE
    ${AXIOM_SDL2_TARGET}
    ${AXIOM_GLES_TARGET}
)

add_library(axiom_game STATIC
    game/player/PlayerController.cpp
    game/mechanics/PerspectiveGrab.cpp
    game/mechanics/Carry.cpp
    game/mechanics/CarryGeometry.cpp
    game/mechanics/HandlingSound.cpp
    game/workshop/ArchitectOverlay.cpp
    game/levels/RingCourt.cpp
    game/levels/Solstice.cpp
    game/levels/Heliograph.cpp
    game/levels/FiveRooms.cpp
    game/levels/Harbour.cpp
    game/levels/Meridian.cpp
    game/levels/Eclipse.cpp
    game/levels/Crossing.cpp
    game/levels/WhiteBridge.cpp
    game/levels/PoolWalk.cpp
    game/levels/NightBridge.cpp
    game/levels/EclipseSound.cpp
    game/levels/EclipseCity.cpp
    game/levels/PrintBuilder.cpp
    game/levels/WhiteCourt.cpp
    game/levels/SplitBridge.cpp
    game/levels/FrameWalks.cpp
    game/levels/Colophon.cpp
    game/levels/Observatory.cpp
    game/levels/Parallax.cpp
    game/levels/PrologueLevels.cpp
)
target_include_directories(axiom_game PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_compile_options(axiom_game PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(axiom_game PUBLIC axiom_engine)

add_executable(axiomfold
    apps/axiom_fold/main.cpp
)
target_compile_options(axiomfold PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(axiomfold PRIVATE
    axiom_game
    axiom_engine
)

if(AXIOM_BUILD_TESTS)
    enable_testing()

    foreach(case IN ITEMS carry five_rooms parallax observatory meridian aperture resonance eclipse colophon crossing)
        add_executable(test_${case} tests/test_${case}.cpp)
        target_compile_options(test_${case} PRIVATE -Wall -Wextra -Wpedantic)
        target_link_libraries(test_${case} PRIVATE axiom_game)
        add_test(NAME ${case} COMMAND test_${case})
    endforeach()
    add_test(NAME ExteriorAndCircuit COMMAND test_meridian "" circuit)
    add_test(NAME FourWorkingWindows COMMAND test_meridian "" windows)
    add_test(NAME ShortBeamRetry COMMAND test_meridian "" short)
    add_test(NAME SealOnOriginalPedestal COMMAND test_meridian "" seal)
    add_test(NAME ReverseTransport COMMAND test_meridian "" reverse)
    add_test(NAME WorkshopDetours COMMAND test_meridian "" detours)
    add_test(NAME BeamEndStop COMMAND test_meridian "" stop)
    add_test(NAME FollowTheBeam COMMAND test_meridian "" follow)
    add_test(NAME UnstackCargo COMMAND test_meridian "" stack)
    add_test(NAME EighthScaleRoute COMMAND test_meridian "" gutter)
    add_executable(test_mesh_views tests/test_mesh_views.cpp)
    target_compile_options(test_mesh_views PRIVATE -Wall -Wextra -Wpedantic)
    target_link_libraries(test_mesh_views PRIVATE axiom_engine)
    add_test(NAME MeshViews COMMAND test_mesh_views)

    add_executable(test_ring_court tests/test_ring_court.cpp)
    target_compile_options(test_ring_court PRIVATE -Wall -Wextra -Wpedantic)
    target_link_libraries(test_ring_court PRIVATE axiom_game axiom_engine)
    add_test(NAME RingCourtTraversal COMMAND test_ring_court)

    add_executable(test_cayley_klein
        tests/test_cayley_klein.cpp
    )
    target_compile_options(test_cayley_klein PRIVATE -Wall -Wextra -Wpedantic)
    target_link_libraries(test_cayley_klein PRIVATE axiom_engine)
    add_test(NAME CayleyKleinInvariants COMMAND test_cayley_klein)

    add_executable(test_geometry_and_io
        tests/test_geometry_and_io.cpp
    )
    target_compile_options(test_geometry_and_io PRIVATE -Wall -Wextra -Wpedantic)
    target_link_libraries(test_geometry_and_io PRIVATE axiom_engine)
    add_test(NAME GeometryAndIoM1 COMMAND test_geometry_and_io)

    add_executable(test_world_and_gameplay
        tests/test_world_and_gameplay.cpp
    )
    target_compile_options(test_world_and_gameplay PRIVATE -Wall -Wextra -Wpedantic)
    target_link_libraries(test_world_and_gameplay PRIVATE axiom_game axiom_engine)
    add_test(NAME WorldAndGameplayM1 COMMAND test_world_and_gameplay)

    add_executable(test_contacts tests/test_contacts.cpp)
    target_compile_options(test_contacts PRIVATE -Wall -Wextra -Wpedantic)
    target_link_libraries(test_contacts PRIVATE axiom_engine)
    add_test(NAME CapsuleContacts COMMAND test_contacts)

    add_executable(test_screen tests/test_screen.cpp)
    target_compile_options(test_screen PRIVATE -Wall -Wextra -Wpedantic)
    target_link_libraries(test_screen PRIVATE axiom_game axiom_engine)
    add_test(NAME ScreenHandling COMMAND test_screen)
endif()
