add_executable(sponza_example)

target_link_libraries(sponza_example PRIVATE keptech::keptech)

KT_BINARY_TARGET(sponza_example)

target_sources(sponza_example
  PRIVATE
     FILE_SET HEADERS
  PRIVATE
    main.cpp
)

target_compile_definitions(sponza_example PRIVATE SPDLOG_ACTIVE_LEVEL=SPDLOG_LEVEL_DEBUG ASSET_DIR="${EXAMPLE_ASSET_DIR}")