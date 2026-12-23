add_library(GraphicsDirectX12 STATIC
  Graphics/DirectX12/FrameCommands.cpp
  Graphics/DirectX12/Pipeline.cpp
  Graphics/DirectX12/Renderer.cpp
  Graphics/DirectX12/Resources.cpp
  Graphics/DirectX12/SurfaceCache.cpp)
target_link_libraries(GraphicsDirectX12 PUBLIC GraphicsCore PRIVATE d3d12 dxgi d3dcompiler)
target_compile_definitions(GraphicsDirectX12 PUBLIC NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
target_include_directories(GraphicsDirectX12 PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")

# Shared C++/HLSL functions are concatenated in dependency order.
set(WATER "")
foreach(part IN ITEMS Waves Seabed Foam WaterLighting)
  set(src "${CMAKE_CURRENT_SOURCE_DIR}/Graphics/Water/Shaders/${part}.hlsli")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${src}")
  file(READ "${src}" body)
  string(APPEND WATER "${body}\n")
endforeach()
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/Graphics/Shaders/Hex.hlsl" HLSL)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS Graphics/Shaders/Hex.hlsl)
configure_file(Graphics/Shader.in Shader.cpp @ONLY)
target_sources(GraphicsDirectX12 PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/Shader.cpp" Graphics/DirectX12/Shader.hpp)

if(GE_EMBED_SHADERS)
  find_program(GE_DXC NAMES dxc)
  if(GE_DXC)
    set(full "${CMAKE_CURRENT_BINARY_DIR}/Surface.hlsl")
    file(CONFIGURE OUTPUT "${full}" CONTENT "@WATER@\n@HLSL@" @ONLY)
    foreach(stage IN ITEMS VS PS)
      string(TOLOWER "${stage}" profile)
      set(header "${CMAKE_CURRENT_BINARY_DIR}/${stage}Program.hpp")
      add_custom_command(OUTPUT "${header}"
        COMMAND "${GE_DXC}" -E ${stage} -T ${profile}_6_0 -O3 -WX -Fh "${header}"
          -Vn ${stage}Program "${full}"
        DEPENDS "${full}" VERBATIM)
      target_sources(GraphicsDirectX12 PRIVATE "${header}")
    endforeach()
    target_compile_definitions(GraphicsDirectX12 PRIVATE GE_EMBED_DXIL)
  else()
    message(STATUS "DXC unavailable. The application will compile the embedded HLSL at startup.")
  endif()
endif()

add_executable(GraphicsEngine WIN32
  Application/Main.cpp
  Application/Window.cpp
  Application/Benchmark.cpp
  Tests/DirectX12.cpp)
target_link_libraries(GraphicsEngine PRIVATE GraphicsDirectX12 user32)
if(BUILD_TESTING)
  add_test(NAME DirectX12 COMMAND GraphicsEngine)
  set_tests_properties(DirectX12 PROPERTIES ENVIRONMENT "GE_DX12_TEST=1" TIMEOUT 60)
endif()

foreach(script IN ITEMS Check Benchmark)
  add_custom_command(TARGET GraphicsEngine POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
      "${CMAKE_CURRENT_SOURCE_DIR}/Win64/${script}.cmd"
      "$<TARGET_FILE_DIR:GraphicsEngine>/${script}.cmd"
    VERBATIM)
endforeach()
