cmake_minimum_required(VERSION 3.22)
project(hollowbrook LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POLICY_VERSION_MINIMUM 3.5 CACHE STRING "" FORCE)

if(MINGW)
  add_link_options(-static -static-libgcc -static-libstdc++)
endif()

include(FetchContent)

# Reuse cached dependencies from coral-bay-cpp if present locally for instant offline configure
set(_CACHED_DEPS "E:/games/coral-bay-cpp/build/_deps")
if(EXISTS "${_CACHED_DEPS}/raylib-src/CMakeLists.txt")
  set(FETCHCONTENT_SOURCE_DIR_RAYLIB "${_CACHED_DEPS}/raylib-src" CACHE PATH "" FORCE)
endif()
if(EXISTS "${_CACHED_DEPS}/joltphysics-src/Build/CMakeLists.txt")
  set(FETCHCONTENT_SOURCE_DIR_JOLTPHYSICS "${_CACHED_DEPS}/joltphysics-src" CACHE PATH "" FORCE)
endif()
if(EXISTS "${_CACHED_DEPS}/nlohmann_json-src/CMakeLists.txt")
  set(FETCHCONTENT_SOURCE_DIR_NLOHMANN_JSON "${_CACHED_DEPS}/nlohmann_json-src" CACHE PATH "" FORCE)
endif()
if(EXISTS "${_CACHED_DEPS}/doctest-src/CMakeLists.txt")
  set(FETCHCONTENT_SOURCE_DIR_DOCTEST "${_CACHED_DEPS}/doctest-src" CACHE PATH "" FORCE)
endif()

set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
  raylib
  URL https://github.com/raysan5/raylib/archive/refs/tags/5.5.tar.gz
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

set(TARGET_UNIT_TESTS OFF CACHE BOOL "" FORCE)
set(TARGET_HELLO_WORLD OFF CACHE BOOL "" FORCE)
set(TARGET_PERFORMANCE_TEST OFF CACHE BOOL "" FORCE)
set(TARGET_SAMPLES OFF CACHE BOOL "" FORCE)
set(TARGET_VIEWER OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(USE_STATIC_MSVC_RUNTIME_LIBRARY OFF CACHE BOOL "" FORCE)
set(INTERPROCEDURAL_OPTIMIZATION OFF CACHE BOOL "" FORCE)
set(ENABLE_ALL_WARNINGS OFF CACHE BOOL "" FORCE)
# Safe MinGW Win64 ABI (SSE4.2 without unaligned AVX stack spills)
set(USE_AVX OFF CACHE BOOL "" FORCE)
set(USE_AVX2 OFF CACHE BOOL "" FORCE)
set(USE_AVX512 OFF CACHE BOOL "" FORCE)
set(USE_F16C OFF CACHE BOOL "" FORCE)
set(USE_FMADD OFF CACHE BOOL "" FORCE)
set(USE_SSE4_2 ON CACHE BOOL "" FORCE)
FetchContent_Declare(
  JoltPhysics
  URL https://github.com/jrouwe/JoltPhysics/archive/refs/tags/v5.2.0.tar.gz
  SOURCE_SUBDIR Build
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

FetchContent_Declare(
  nlohmann_json
  URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

FetchContent_Declare(
  doctest
  URL https://github.com/doctest/doctest/archive/refs/tags/v2.4.11.tar.gz
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

FetchContent_MakeAvailable(raylib JoltPhysics nlohmann_json doctest)

add_library(hb_sim STATIC
  src/core/math.cpp
  src/world/city_layout.cpp
  src/world/building_kit.cpp
  src/world/city_gen.cpp
  src/physics/jolt_world.cpp
  src/physics/vehicle_physics.cpp
  src/gameplay/traffic_ped_ai.cpp
  src/gameplay/demo_world.cpp
)
target_include_directories(hb_sim PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(hb_sim PUBLIC Jolt nlohmann_json::nlohmann_json)
if(MINGW)
  target_compile_options(hb_sim PRIVATE -msse4.2 -mpopcnt -mlzcnt -mbmi -mfpmath=sse)
endif()

add_executable(hollowbrook
  src/main.cpp
  src/render/world_renderer.cpp
  src/render/actor_renderer.cpp
  src/ui/demo_hud.cpp
  src/audio/audio_system.cpp
)
target_include_directories(hollowbrook PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(hollowbrook PRIVATE hb_sim raylib)
if(WIN32)
  target_link_libraries(hollowbrook PRIVATE winmm gdi32 opengl32)
endif()
if(MINGW)
  target_compile_options(hollowbrook PRIVATE -msse4.2 -mpopcnt -mlzcnt -mbmi -mfpmath=sse)
endif()

enable_testing()
add_executable(hollowbrook_tests
  tests/test_city_physics.cpp
)
target_link_libraries(hollowbrook_tests PRIVATE hb_sim doctest::doctest)
if(MINGW)
  target_compile_options(hollowbrook_tests PRIVATE -msse4.2 -mpopcnt -mlzcnt -mbmi -mfpmath=sse)
endif()
add_test(NAME hollowbrook_tests COMMAND hollowbrook_tests)
