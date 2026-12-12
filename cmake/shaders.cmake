set(KT_SHADER_OPT_LEVELS "0" "1" "3")
set(KT_SHADER_OPT_LEVEL_DEBUG "0" CACHE STRING "Optimization level for shader compilation in Debug mode")
set(KT_SHADER_OPT_LEVEL_RELEASE "3" CACHE STRING "Optimization level for shader compilation in Release mode")

function(batch_shaders target)
  set(SINGLEVALUE NAMESPACE BASE_DIR OUTPUT_DIR LINK)
  set(MULTIVALUE SOURCES INCLUDES)
  cmake_parse_arguments(PARSE_ARGV 0 arg "" "${SINGLEVALUE}" "${MULTIVALUE}")

  message(STATUS "KT_PRECOMPILED_LIB_PATH: ${KT_PRECOMPILED_LIB_PATH}")

  if(arg_BASE_DIR)
    set(BASE_DIR ${arg_BASE_DIR})
  else()
    set(BASE_DIR ${CMAKE_CURRENT_SOURCE_DIR})
  endif()

  file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/shaders)

  set(IN_FILES "")
  set(OUT_HEADERS "")
  set(OUT_SOURCES "")

  foreach(source ${arg_SOURCES})
    set(IN_FILE ${BASE_DIR}/${source}.slang)
    if (arg_OUTPUT_DIR)
      set(OUT_HEADER ${CMAKE_BINARY_DIR}/shaders/$<CONFIG>/gen/shaders/${arg_OUTPUT_DIR}/${source}.h)
      set(OUT_SOURCE ${CMAKE_BINARY_DIR}/shaders/$<CONFIG>/gen/shaders/${arg_OUTPUT_DIR}/${source}.cpp)
    else()
      set(OUT_HEADER ${CMAKE_BINARY_DIR}/shaders/$<CONFIG>/gen/shaders/${source}.h)
      set(OUT_SOURCE ${CMAKE_BINARY_DIR}/shaders/$<CONFIG>/gen/shaders/${source}.cpp)
    endif()

    list(APPEND OUT_HEADERS ${OUT_HEADER})
    list(APPEND OUT_SOURCES ${OUT_SOURCE})
    list(APPEND IN_FILES ${IN_FILE})
  endforeach()

  add_custom_command(
    OUTPUT ${OUT_HEADERS} ${OUT_SOURCES}
    DEPENDS ${IN_FILES} Keptech_shader_lib Keptech_shader_embedder
    COMMAND Keptech_shader_embedder --batch
    $<$<CONFIG:Debug>:-O${KT_SHADER_OPT_LEVEL_DEBUG}>$<$<CONFIG:RelWithDebInfo,Release,Profile>:-O${KT_SHADER_OPT_LEVEL_RELEASE}>
    $<$<CONFIG:Debug,RelWithDebInfo>:-d>
    ${arg_NAMESPACE} ${BASE_DIR} ${CMAKE_BINARY_DIR}/shaders/$<CONFIG>/gen/shaders/${arg_OUTPUT_DIR}/ ${arg_SOURCES}
    COMMENT "Compiling shader [$<$<CONFIG:Debug>:${KT_SHADER_OPT_LEVEL_DEBUG}>$<$<CONFIG:RelWithDebInfo,Release,Profile>:${KT_SHADER_OPT_LEVEL_RELEASE}>] [$<$<CONFIG:Debug,RelWithDebInfo>:d] ${IN_FILE} -> ${OUT_HEADER}"
    VERBATIM
  )

  set_source_files_properties(${OUT_HEADERS} ${OUT_SOURCES} PROPERTIES GENERATED TRUE)

  if (NOT TARGET ${target}_shaders)
    add_library(${target}_shaders)
    target_link_libraries(${target}_shaders PUBLIC keptech::shaders)
  endif()

  target_sources(${target}_shaders PUBLIC FILE_SET HEADERS BASE_DIRS "${CMAKE_BINARY_DIR}/shaders/$<CONFIG>/gen" FILES ${OUT_HEADERS} PRIVATE ${OUT_SOURCES})

  if (NOT arg_LINK)
    set(arg_LINK PRIVATE)
  endif()

  target_link_libraries(${target} ${arg_LINK} ${target}_shaders)
endfunction()
