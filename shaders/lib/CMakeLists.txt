set(KT_LIB_SHADER_FILES
    attribs.slang
    buffers.slang
    camera.slang
    formats.slang
    frustum.slang
    keptech.slang
    lighting.slang
    material.slang
    maths.slang
    mesh.slang
    packing.slang
    samplers.slang
    sphere.slang
    struct.slang
    vertex.slang
)

find_program(SLANG_EXECUTABLE NAMES slangc)

if (NOT SLANG_EXECUTABLE)
    message(FATAL_ERROR "SLANG_EXECUTABLE not found. Please install Slang and ensure it is in your PATH.")
endif()

set(KT_PRECOMPILED_LIB_PATH ${CMAKE_CURRENT_SOURCE_DIR}/keptech.slang-module)
set(KT_PRECOMPILED_LIB_PATH ${KT_PRECOMPILED_LIB_PATH} PARENT_SCOPE)

message(STATUS "SLANG_EXECUTABLE: ${SLANG_EXECUTABLE}")
message(STATUS "KT_PRECOMPILED_LIB_PATH: ${KT_PRECOMPILED_LIB_PATH}")
message(STATUS "KT_LIB_SHADER_FILES: ${KT_LIB_SHADER_FILES}")

add_custom_target(Keptech_shader_lib ALL slangc keptech.slang -o keptech.slang-module
    DEPENDS ${KT_LIB_SHADER_FILES}
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    COMMENT "Precompiling Keptech shader library"
    VERBATIM
    SOURCES ${KT_LIB_SHADER_FILES}
)
