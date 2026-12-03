cmake_minimum_required(VERSION 3.16)
project(core_bridge LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
  message(FATAL_ERROR "core_bridge local tests use MSYS2 mingw64, not MSVC")
endif()

add_library(core_bridge STATIC
  src/runtime_bridge_stub.cpp
  src/vfs_patch_loader.cpp
  src/encoding_font_mgr.cpp
  src/plugin_registry.cpp
)
target_include_directories(core_bridge
  PUBLIC include
  PRIVATE src
)
target_compile_options(core_bridge PRIVATE -Wall -Wextra -Wpedantic)

add_executable(bridge_smoke_test tests/bridge_smoke_test.cpp)
target_link_libraries(bridge_smoke_test PRIVATE core_bridge)
target_compile_options(bridge_smoke_test PRIVATE -Wall -Wextra -Wpedantic)
