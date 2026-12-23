cmake_minimum_required(VERSION 3.25)
# A second source tree here shadows root-relative includes in World headers.
foreach(relative_path IN ITEMS World/World/Hex.hpp World/World/Terrain.hpp World/CMakeLists.txt)
  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${relative_path}")
    message(FATAL_ERROR
      "Nested Graphics Engine sources found at ${relative_path}. "
      "Extract into an empty directory and open the top-level CMakeLists.txt in CLion.")
  endif()
endforeach()

project("Graphics Engine" VERSION 6.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(BUILD_TESTING "Build and register the engine tests" ON)
if(BUILD_TESTING)
  enable_testing()
endif()
find_package(Threads REQUIRED)
option(GE_PREVIEW "Build the CPU reference renderer and benchmark" OFF)
option(GE_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
option(GE_SANITIZERS "Use AddressSanitizer and UndefinedBehaviorSanitizer on Linux" OFF)
option(GE_EMBED_SHADERS "Embed Shader Model 6.0 bytecode when DXC is installed" ON)

add_library(GraphicsOptions INTERFACE)
target_compile_features(GraphicsOptions INTERFACE cxx_std_23)
target_include_directories(GraphicsOptions INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}")
if(MSVC)
  target_compile_options(GraphicsOptions INTERFACE /W4 /utf-8 /permissive- /Zc:__cplusplus
    $<$<BOOL:${GE_WARNINGS_AS_ERRORS}>:/WX>)
else()
  target_compile_options(GraphicsOptions INTERFACE -Wall -Wextra -Wpedantic
    $<$<BOOL:${GE_WARNINGS_AS_ERRORS}>:-Werror>)
endif()
if(GE_SANITIZERS)
  if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR NOT CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    message(FATAL_ERROR "GE_SANITIZERS requires a Linux GCC or Clang build")
  endif()
  target_compile_options(GraphicsOptions INTERFACE -fno-omit-frame-pointer -fsanitize=address,undefined)
  target_link_options(GraphicsOptions INTERFACE -fsanitize=address,undefined)
endif()

add_library(GraphicsCore STATIC
  Camera/Picking.cpp
  Graphics/Coast/Dressing.cpp
  Graphics/Coast/Surface.cpp
  Graphics/DrawPlan.cpp
  Graphics/Mesh.cpp)
target_link_libraries(GraphicsCore PUBLIC GraphicsOptions Threads::Threads)

if(BUILD_TESTING OR GE_PREVIEW)
  add_library(GraphicsPreviewOptions STATIC Tools/Preview/Options.cpp)
  target_link_libraries(GraphicsPreviewOptions PUBLIC GraphicsOptions)
endif()

if(BUILD_TESTING)
  foreach(suite IN ITEMS Map Water Coast Ocean Render Options Controls)
    add_executable(${suite}Tests Tests/${suite}.cpp)
    target_link_libraries(${suite}Tests PRIVATE GraphicsCore)
    add_test(NAME ${suite} COMMAND ${suite}Tests)
  endforeach()
  target_link_libraries(OptionsTests PRIVATE GraphicsPreviewOptions)
endif()

if(GE_PREVIEW)
  find_package(OpenMP QUIET)
  add_executable(GraphicsPreview Tools/Preview/Main.cpp)
  add_executable(GraphicsBenchmark Benchmarks/CPU.cpp)
  foreach(tool IN ITEMS GraphicsPreview GraphicsBenchmark)
    target_link_libraries(${tool} PRIVATE GraphicsCore GraphicsPreviewOptions)
    if(OpenMP_CXX_FOUND)
      target_link_libraries(${tool} PRIVATE OpenMP::OpenMP_CXX)
    endif()
  endforeach()
endif()

if(WIN32)
  include(cmake/DirectX12.cmake)
endif()
