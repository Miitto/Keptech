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
    shadows.cpp
    skybox.cpp
    ssao.cpp
    ssr.cpp
)

batch_shaders(Keptech
  NAMESPACE
    shaders::kt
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
    lightCombine
    pointLight
    shadows
    skybox
    ssao
  IMPORTS
    keptech
)

shader_link_def(MODULE lightCombineUseAmbient VARS AMBIENT_CONFIG:uint=1)
shader_link_def(MODULE lightCombineUseIbl VARS AMBIENT_CONFIG:uint=2)

shader_file(Keptech MODULE lightCombine NAME lightCombineAmbient NAMESPACE shaders::kt OUTPUT_DIR keptech IMPORTS keptech lightCombineUseAmbient)
shader_file(Keptech MODULE lightCombine NAME lightCombineIbl NAMESPACE shaders::kt OUTPUT_DIR keptech IMPORTS keptech lightCombineUseIbl)

shader_file(Keptech MODULE ssr NAME ssrUvs NAMESPACE shaders::kt OUTPUT_DIR keptech IMPORTS keptech ENTRY_POINTS calcUvs)
shader_file(Keptech MODULE ssr NAME ssrReflect NAMESPACE shaders::kt OUTPUT_DIR keptech IMPORTS keptech ENTRY_POINTS reflections)
shader_file(Keptech MODULE ssr NAME ssrCombine NAMESPACE shaders::kt OUTPUT_DIR keptech IMPORTS keptech ENTRY_POINTS combine)