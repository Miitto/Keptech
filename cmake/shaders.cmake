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

  target_sources(compile_shaders PRIVATE ${IN_FILES})

  target_sources(${target}_shaders PUBLIC FILE_SET HEADERS BASE_DIRS "${CMAKE_BINARY_DIR}/shaders/$<CONFIG>/gen" FILES ${OUT_HEADERS} PRIVATE ${OUT_SOURCES})

  if (NOT arg_LINK)
    set(arg_LINK PRIVATE)
  endif()

  target_link_libraries(${target} ${arg_LINK} ${target}_shaders)
endfunction()

function(shader_library)
  set(SINGLE_VALUE NAME BASE_DIR)
  set(MULTI_VALUE INCLUDES)
  cmake_parse_arguments(PARSE_ARGV 0 arg "" "${SINGLE_VALUE}" "${MULTI_VALUE}")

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

function(shader_link_def)
  set(SINGLE_VALUE MODULE)
  set(MULTI_VALUE VARS IMPORTS)
  cmake_parse_arguments(PARSE_ARGV 0 arg "" "${SINGLE_VALUE}" "${MULTI_VALUE}")

  if (NOT arg_MODULE)
    message(FATAL_ERROR "shader_link_def() requires a MODULE argument")
  endif()
  if (NOT arg_VARS)
    message(FATAL_ERROR "shader_link_def() requires a VARS argument")
  endif()

  file(APPEND ${KT_SHADER_INFO_FILE} "LINK_DEF\n")
  file(APPEND ${KT_SHADER_INFO_FILE} "  MODULE ${arg_MODULE}\n")
  file(APPEND ${KT_SHADER_INFO_FILE} "  VARS\n")
  foreach(var ${arg_VARS})
    file(APPEND ${KT_SHADER_INFO_FILE} "    ${var}\n")
  endforeach()
  file(APPEND ${KT_SHADER_INFO_FILE} "  END\n")
  file(APPEND ${KT_SHADER_INFO_FILE} "  IMPORTS\n")
  foreach(import ${arg_IMPORTS})
    file(APPEND ${KT_SHADER_INFO_FILE} "    ${import}\n")
  endforeach()
  file(APPEND ${KT_SHADER_INFO_FILE} "  END\nEND\n\n")
endfunction()

function(shader_file target)
  set(SINGLE_VALUE MODULE NAME NAMESPACE BASE_DIR OUTPUT_DIR)
  set(MULTI_VALUE IMPORTS ENTRY_POINTS)
  cmake_parse_arguments(PARSE_ARGV 0 arg "" "${SINGLE_VALUE}" "${MULTI_VALUE}")

  if (NOT arg_MODULE)
    message(FATAL_ERROR "shader_file() requires a MODULE argument")
  endif()

  if (NOT arg_NAME)
    set(arg_NAME ${arg_MODULE})
  endif()

  if (NOT arg_BASE_DIR)
    set(arg_BASE_DIR ${CMAKE_CURRENT_SOURCE_DIR})
  endif()

  file(APPEND ${KT_SHADER_INFO_FILE} "FILE\n")
  file(APPEND ${KT_SHADER_INFO_FILE} "  MODULE ${arg_MODULE}\n")
  file(APPEND ${KT_SHADER_INFO_FILE} "  NAME ${arg_NAME}\n")
  if (arg_NAMESPACE)
    file(APPEND ${KT_SHADER_INFO_FILE} "  NAMESPACE ${arg_NAMESPACE}\n")
  endif()
  file(APPEND ${KT_SHADER_INFO_FILE} "  BASE_DIR ${arg_BASE_DIR}\n")
  if (arg_OUTPUT_DIR)
    file(APPEND ${KT_SHADER_INFO_FILE} "  OUTPUT_DIR ${arg_OUTPUT_DIR}\n")
  endif()
  if (arg_ENTRY_POINTS)
    file(APPEND ${KT_SHADER_INFO_FILE} "  ENTRY_POINTS\n")
    foreach(entry_point ${arg_ENTRY_POINTS})
      file(APPEND ${KT_SHADER_INFO_FILE} "    ${entry_point}\n")
    endforeach()
    file(APPEND ${KT_SHADER_INFO_FILE} "  END\n")
  endif()
  file(APPEND ${KT_SHADER_INFO_FILE} "  IMPORTS\n")
  foreach(import ${arg_IMPORTS})
    file(APPEND ${KT_SHADER_INFO_FILE} "    ${import}\n")
  endforeach()
  file(APPEND ${KT_SHADER_INFO_FILE} "  END\nEND\n\n")

  set(IN_FILE ${arg_BASE_DIR}/${arg_MODULE}.slang)
  if (arg_OUTPUT_DIR)
    set(OUT_HEADER ${CMAKE_BINARY_DIR}/shaders/$<CONFIG>/gen/shaders/${arg_OUTPUT_DIR}/${arg_NAME}.h)
    set(OUT_SOURCE ${CMAKE_BINARY_DIR}/shaders/$<CONFIG>/gen/shaders/${arg_OUTPUT_DIR}/${arg_NAME}.cpp)
  else()
    set(OUT_HEADER ${CMAKE_BINARY_DIR}/shaders/$<CONFIG>/gen/shaders/${arg_NAME}.h)
    set(OUT_SOURCE ${CMAKE_BINARY_DIR}/shaders/$<CONFIG>/gen/shaders/${arg_NAME}.cpp)
  endif()

  add_custom_command(
    OUTPUT ${OUT_HEADER} ${OUT_SOURCE}
    COMMAND echo Compiled shader file ${arg_NAME}
    DEPENDS ${IN_FILE} Keptech_shader_embedder
    COMMENT ""
  )

  add_library(${target}_${arg_NAME}_shader)
  target_sources(${target}_${arg_NAME}_shader PUBLIC FILE_SET HEADERS BASE_DIRS "${CMAKE_BINARY_DIR}/shaders/$<CONFIG>/gen" FILES ${OUT_HEADER} PRIVATE ${OUT_SOURCE})

  target_link_libraries(${target}_${arg_NAME}_shader PUBLIC keptech::shaders)
  target_link_libraries(${target} PRIVATE ${target}_${arg_NAME}_shader)
  add_dependencies(${target}_${arg_NAME}_shader compile_shaders)
endfunction()