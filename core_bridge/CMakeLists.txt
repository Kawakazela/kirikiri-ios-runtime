cmake_minimum_required(VERSION 3.16)
project(core_bridge LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
  message(FATAL_ERROR "core_bridge local tests use MSYS2 mingw64, not MSVC")
endif()

option(KRKR_USE_STUB "Link the stub backend instead of krkrsdl2" ON)

set(BRIDGE_SOURCES
  src/profile_json.cpp
  src/vfs_patch_loader.cpp
  src/encoding_font_mgr.cpp
  src/plugin_registry.cpp
)

if(KRKR_USE_STUB)
  list(APPEND BRIDGE_SOURCES src/runtime_bridge_stub.cpp)
else()
  list(APPEND BRIDGE_SOURCES src/runtime_bridge_krkr.cpp)
  if(IOS OR CMAKE_SYSTEM_NAME STREQUAL "iOS")
    list(APPEND BRIDGE_SOURCES src/ios_host_view.mm)
  endif()
  set(KRKRSDL2_EMBEDDABLE ON CACHE BOOL "Build a static library and do not own UIApplicationMain" FORCE)
  set(KRKR_ENGINE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../third_party/krkrsdl2")
  add_subdirectory("${KRKR_ENGINE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/krkrsdl2")
endif()

add_library(core_bridge STATIC ${BRIDGE_SOURCES})
target_include_directories(core_bridge
  PUBLIC include
  PRIVATE src
)
target_compile_options(core_bridge PRIVATE -Wall -Wextra -Wpedantic)

if(NOT KRKR_USE_STUB)
  if(NOT TARGET "${KRKRSDL2_NAME}")
    message(FATAL_ERROR "krkrsdl2 did not export KRKRSDL2_NAME")
  endif()
  target_link_libraries(core_bridge PUBLIC "${KRKRSDL2_NAME}")
  target_include_directories(core_bridge PRIVATE
    "${KRKR_ENGINE_DIR}/src/core/sdl2"
    "${KRKR_ENGINE_DIR}/src/config"
    "${KRKR_ENGINE_DIR}/external/krkrz/tjs2"
    "${KRKR_ENGINE_DIR}/external/krkrz/base"
    "${KRKR_ENGINE_DIR}/external/SDL/include"
  )
  target_compile_definitions(core_bridge PRIVATE TVP_COMPILING_KRKRSDL2)
  if(IOS OR CMAKE_SYSTEM_NAME STREQUAL "iOS")
    target_compile_definitions(core_bridge PRIVATE KRKR_HAS_IOS_HOST=1)
  endif()
endif()

add_executable(bridge_smoke_test tests/bridge_smoke_test.cpp)
target_link_libraries(bridge_smoke_test PRIVATE core_bridge)
target_compile_options(bridge_smoke_test PRIVATE -Wall -Wextra -Wpedantic)

if(NOT KRKR_USE_STUB)
  add_executable(bridge_krkr_smoke tests/bridge_krkr_smoke.cpp)
  target_link_libraries(bridge_krkr_smoke PRIVATE core_bridge)
  target_compile_options(bridge_krkr_smoke PRIVATE -Wall -Wextra -Wpedantic)
endif()
