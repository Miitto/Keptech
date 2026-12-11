target_sources(Keptech
  PRIVATE
    colorGrade.cpp
    computeBlur.cpp
    data.cpp
    debug.cpp
    fxaa.cpp
    geometry.cpp
    hbao.cpp
    lightCombine.cpp
    lights.cpp
    skybox.cpp
    ssao.cpp
)

compile_shader(Keptech
  NAMESPACE shaders::kt
  BASE_DIR
    ${CMAKE_CURRENT_SOURCE_DIR}
  OUTPUT_DIR
    keptech
  LINK PRIVATE
  SOURCES
    colorGrade
    computeBlur
    debug
    fxaa
    geometry
    integrateBrdf
    pointLight
    lightCombine
    skybox
    ssao
)