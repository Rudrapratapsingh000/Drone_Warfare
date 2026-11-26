cmake_minimum_required(VERSION 3.20)
project(DroneWarfare VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Ensure C dependencies (e.g. FreeGLUT 3.8.0) compile cleanly under GCC 16
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Locate FreeGLUT 3.8.0 source on disk (reuses existing installation)
set(FREEGLUT_SOURCE_DIR "C:/glut/freeglut-3.8.0" CACHE PATH "Path to FreeGLUT 3.8.0 source")
if(NOT EXISTS "${FREEGLUT_SOURCE_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "FreeGLUT source not found at ${FREEGLUT_SOURCE_DIR}")
endif()

set(FREEGLUT_BUILD_DEMOS OFF CACHE BOOL "" FORCE)
set(FREEGLUT_BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(FREEGLUT_BUILD_STATIC_LIBS ON CACHE BOOL "" FORCE)
add_subdirectory("${FREEGLUT_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/freeglut-build" EXCLUDE_FROM_ALL)

# GNU windres fails on spaces in -I paths (e.g. "Drone Warfare"); omit DLL version RC from static lib
if(TARGET freeglut_static)
    get_target_property(_fg_sources freeglut_static SOURCES)
    if(_fg_sources)
        list(FILTER _fg_sources EXCLUDE REGEX "freeglut\\.rc$")
        set_target_properties(freeglut_static PROPERTIES SOURCES "${_fg_sources}")
    endif()
endif()

# Locate GLEW 2.3.1 (x64) on disk
set(GLEW_ROOT_DIR "C:/glew-2.3.1" CACHE PATH "Path to GLEW 2.3.1")
if(NOT EXISTS "${GLEW_ROOT_DIR}/include/GL/glew.h")
    message(FATAL_ERROR "GLEW headers not found at ${GLEW_ROOT_DIR}")
endif()

# Core headless simulation & geometry library (unit-testable without GL window)
add_library(drone_core_sim STATIC
    src/core/Logger.cpp
    src/core/Time.cpp
    src/core/Configuration.cpp
    src/core/GameStateManager.cpp
    src/geometry/PrimitiveMeshGenerator.cpp
    src/geometry/DroneMeshBuilder.cpp
    src/geometry/ModelLoader.cpp
    src/physics/CollisionSystem.cpp
    src/world/Arena.cpp
    src/entities/Drone.cpp
    src/ai/NavigationGraph.cpp
    src/ai/AIController.cpp
    src/gameplay/MatchManager.cpp
    src/effects/ParticleSystem.cpp
)

target_include_directories(drone_core_sim PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/nlohmann"
)

if(MINGW)
    target_compile_options(drone_core_sim PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Main Game Executable
add_executable(drone_warfare
    src/main.cpp
    src/core/Application.cpp
    src/platform/InputManager.cpp
    src/platform/Window.cpp
    src/renderer/Shader.cpp
    src/renderer/Mesh.cpp
    src/renderer/Texture.cpp
    src/renderer/MaterialMapper.cpp
    src/renderer/Camera.cpp
    src/renderer/ResourceManager.cpp
    src/renderer/Renderer.cpp
    src/renderer/StbImpl.cpp
    src/world/ArenaRenderer.cpp
    src/entities/DroneRenderer.cpp
    src/ui/UIRenderer.cpp
    src/ui/GameUI.cpp
    src/audio/AudioManager.cpp
)

target_include_directories(drone_warfare PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/stb"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/miniaudio"
    "${FREEGLUT_SOURCE_DIR}/include"
    "${GLEW_ROOT_DIR}/include"
)

target_compile_definitions(drone_warfare PRIVATE
    FREEGLUT_STATIC
    NOMINMAX
    WIN32_LEAN_AND_MEAN
)

target_link_libraries(drone_warfare PRIVATE
    drone_core_sim
    freeglut_static
    "${GLEW_ROOT_DIR}/lib/Release/x64/glew32.lib"
    opengl32
    glu32
    winmm
    gdi32
)

if(MINGW)
    target_compile_options(drone_warfare PRIVATE -Wall -Wextra)
endif()

# Copy glew32.dll and runtime assets next to executable for direct running
add_custom_command(TARGET drone_warfare POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${GLEW_ROOT_DIR}/bin/Release/x64/glew32.dll"
        "$<TARGET_FILE_DIR:drone_warfare>/glew32.dll"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/shaders"
        "$<TARGET_FILE_DIR:drone_warfare>/shaders"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/config"
        "$<TARGET_FILE_DIR:drone_warfare>/config"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/assets"
        "$<TARGET_FILE_DIR:drone_warfare>/assets"
)

# Testing (Catch2 v3 amalgamated)
enable_testing()
add_library(catch2_amalgamated STATIC
    third_party/catch2/catch_amalgamated.cpp
)
target_include_directories(catch2_amalgamated PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/catch2"
)

add_executable(drone_tests
    tests/unit/test_core.cpp
)
target_link_libraries(drone_tests PRIVATE
    drone_core_sim
    catch2_amalgamated
)

include(CTest)
add_test(NAME DroneWarfareUnitTests COMMAND drone_tests WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
