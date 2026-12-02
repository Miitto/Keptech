foreach (lang IN ITEMS C CXX)
  set("CMAKE_${lang}_CLANG_TIDY_save" "${CMAKE_${lang}_CLANG_TIDY}")
  set("CMAKE_${lang}_CLANG_TIDY" "")
endforeach ()

include(ktx)
include(glm)
include(sdl)
include(slang)
include(spdlog)
include(mesh_optimizer)
include(fastgltf)
include(entt)
include(jolt)
include(pix)

if(KT_BUILD_TESTS)
  find_package(Catch2 QUIET)

  FetchContent_Declare(
  Catch2
  GIT_REPOSITORY https://github.com/catchorg/Catch2.git
  GIT_TAG        v3.8.1 # or a later release
  )

  FetchContent_MakeAvailable(Catch2)
  list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
endif()

add_library(Keptech_Deps INTERFACE)
add_library(keptech::deps ALIAS Keptech_Deps)

include(tracy)
target_compile_definitions(Keptech_Deps INTERFACE $<$<CONFIG:Profile>:TRACY_ENABLE KT_PROFILE TRACY_NO_INTERNAL_MESSAGE>)
target_link_libraries(Keptech_Deps INTERFACE $<$<CONFIG:Profile>:TracyClient>)

if(RHI_BACKEND STREQUAL "Vulkan")
  include(vulkan)
  find_vulkan(23)
  link_vulkan(Keptech_Deps INTERFACE)
  target_compile_definitions(Keptech_Deps INTERFACE KT_VULKAN=1 KT_RHI_STRING="Vulkan")
elseif(RHI_BACKEND STREQUAL "DX12")
  include(d3d12memalloc)
  target_compile_definitions(Keptech_Deps INTERFACE KT_DX12=1 KT_RHI_STRING="DX12"
    $<$<CONFIG:Debug>:USE_PIX=1>
  )
  add_pix_target(ktpix CACHE_PREFIX KT)
  target_link_libraries(Keptech_Deps INTERFACE
    D3D12MemoryAllocator
    d3d12.lib
    dxgi.lib
    d3dcompiler.lib
    ktpix
  )
endif()

add_subdirectory(vendor/imgui imgui SYSTEM)
add_subdirectory(vendor/stb stb SYSTEM)

target_link_libraries(Keptech_Deps INTERFACE
  imgui::imgui
  spdlog::spdlog
  glm::glm
  EnTT::EnTT
  stb::stb
  kt::ktx
  meshoptimizer
  fastgltf::fastgltf
  kt::jolt
)
target_compile_definitions(Keptech_Deps INTERFACE GLM_FORCE_RADIANS GLM_FORCE_DEPTH_ZERO_TO_ONE GLM_FORCE_LEFT_HANDED WIN32_LEAN_AND_MEAN NOMINMAX=1)

foreach (lang IN ITEMS C CXX)
  set("CMAKE_${lang}_CLANG_TIDY" "${CMAKE_${lang}_CLANG_TIDY_save}")
endforeach ()