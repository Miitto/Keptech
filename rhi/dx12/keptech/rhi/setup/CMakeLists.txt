target_sources(Keptech_RHI
  PRIVATE
    imgui.cpp
    pipelines.cpp
    setup.cpp
)

batch_shaders(Keptech_RHI
  NAMESPACE
    shaders::kt
  BASE_DIR
    ${CMAKE_SOURCE_DIR}/shaders
  OUTPUT_DIR
    keptech/rhi
  LINK PRIVATE
  SOURCES
    blit
    compressToBC6HUF
    compressToBC6HUFCube
    cubeFromEquirectangular
    convoluteIrradiance
    preFilterEnvMap
    generateMips
  IMPORTS
    keptech
)