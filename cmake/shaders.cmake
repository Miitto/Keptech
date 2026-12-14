set(KT_SHADER_OPT_LEVELS "0" "1" "3")
set(KT_SHADER_OPT_LEVEL_DEBUG "0" CACHE STRING "Optimization level for shader compilation in Debug mode")
set(KT_SHADER_OPT_LEVEL_RELEASE "3" CACHE STRING "Optimization level for shader compilation in Release mode")

set(KT_SHADER_INFO_FILE ${CMAKE_BINARY_DIR}/shaders/shaderInfo.txt)

file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/shaders)
file(TOUCH ${KT_SHADER_INFO_FILE})
file(WRITE ${KT_SHADER_INFO_FILE})

add_custom_target(compile_shaders
  COMMAND Keptech_shader_embedder
  $<$<CONFIG:Debug>:-O${KT_SHADER_OPT_LEVEL_DEBUG}>$<$<CONFIG:RelWithDebInfo,Release,Profile>:-O${KT_SHADER_OPT_LEVEL_RELEASE}>
  $<$<CONFIG:Debug,RelWithDebInfo>:-d>
  ${KT_SHADER_INFO_FILE} $<CONFIG>
  COMMENT "Compiling shaders"
)

function(batch_shaders target)
  set(SINGLEVALUE NAMESPACE BASE_DIR OUTPUT_DIR LINK)
  set(MULTIVALUE SOURCES IMPORTS)
  cmake_parse_arguments(PARSE_ARGV 0 arg "" "${SINGLEVALUE}" "${MULTIVALUE}")

  file(APPEND ${KT_SHADER_INFO_FILE} "BATCH\n")
  if (arg_NAMESPACE)
    file(APPEND ${KT_SHADER_INFO_FILE} "  NAMESPACE ${arg_NAMESPACE}\n")
  endif()

  if(arg_BASE_DIR)
    set(BASE_DIR ${arg_BASE_DIR})
  else()
    set(BASE_DIR ${CMAKE_CURRENT_SOURCE_DIR})
  endif()

  file(APPEND ${KT_SHADER_INFO_FILE} "  BASE_DIR ${BASE_DIR}\n")
  file(APPEND ${KT_SHADER_INFO_FILE} "  OUTPUT_DIR ${arg_OUTPUT_DIR}\n  FILES\n")


  set(IN_FILES "")
  set(OUT_HEADERS "")
  set(OUT_SOURCES "")

  foreach(source ${arg_SOURCES})
    file(APPEND ${KT_SHADER_INFO_FILE} "    ${source}\n")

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

  file(APPEND ${KT_SHADER_INFO_FILE} "  END\n  IMPORTS\n")
  foreach(import ${arg_IMPORTS})
    file(APPEND ${KT_SHADER_INFO_FILE} "    ${import}\n")
  endforeach()

  file(APPEND ${KT_SHADER_INFO_FILE} "  END\nEND\n\n")

  add_custom_command(
    OUTPUT ${OUT_HEADERS} ${OUT_SOURCES}
    COMMAND echo Compiled shaders for target ${target}
    DEPENDS ${IN_FILES} Keptech_shader_embedder
    COMMENT ""
  )

  if (NOT TARGET ${target}_shaders)
    add_library(${target}_shaders)
    target_link_libraries(${target}_shaders PUBLIC keptech::shaders)
    add_dependencies(${target}_shaders compile_shaders)
  endif()


  target_sources(${target}_shaders PUBLIC FILE_SET HEADERS BASE_DIRS "${CMAKE_BINARY_DIR}/shaders/$<CONFIG>/gen" FILES ${OUT_HEADERS} PRIVATE ${OUT_SOURCES})

  if (NOT arg_LINK)
    set(arg_LINK PRIVATE)
  endif()

  target_link_libraries(${target} ${arg_LINK} ${target}_shaders)
endfunction()

function(shader_library)
  set(SINGLEVALUE NAME BASE_DIR)
  set(MULTIVALUE INCLUDES)
  cmake_parse_arguments(PARSE_ARGV 0 arg "" "${SINGLEVALUE}" "${MULTIVALUE}")

  if (NOT arg_NAME)
    message(FATAL_ERROR "shader_library() requires a NAME argument")
  endif()

  if (NOT arg_BASE_DIR)
    set(arg_BASE_DIR ${CMAKE_CURRENT_SOURCE_DIR})
  endif()

  file(APPEND ${KT_SHADER_INFO_FILE} "LIBRARY\n")
  file(APPEND ${KT_SHADER_INFO_FILE} "  NAME ${arg_NAME}\n")
  file(APPEND ${KT_SHADER_INFO_FILE} "  BASE_DIR ${arg_BASE_DIR}\n")
  file(APPEND ${KT_SHADER_INFO_FILE} "  INCLUDES\n")
  foreach(include ${arg_INCLUDES})
    file(APPEND ${KT_SHADER_INFO_FILE} "    ${include}\n")
  endforeach()
  file(APPEND ${KT_SHADER_INFO_FILE} "  END\nEND\n\n")
endfunction()