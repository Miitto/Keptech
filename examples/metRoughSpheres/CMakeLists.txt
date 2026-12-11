add_executable(metRoughSpheres_example)

target_link_libraries(metRoughSpheres_example PRIVATE keptech::keptech)

KT_BINARY_TARGET(metRoughSpheres_example)

target_sources(metRoughSpheres_example
  PRIVATE
     FILE_SET HEADERS
  PRIVATE
    main.cpp
)

target_compile_definitions(metRoughSpheres_example PRIVATE SPDLOG_ACTIVE_LEVEL=SPDLOG_LEVEL_DEBUG ASSET_DIR="${EXAMPLE_ASSET_DIR}")