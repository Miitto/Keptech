add_executable(helmet_example)

target_link_libraries(helmet_example PRIVATE keptech::keptech)

KT_BINARY_TARGET(helmet_example)

target_sources(helmet_example
  PRIVATE
     FILE_SET HEADERS
  PRIVATE
    main.cpp
)

target_compile_definitions(helmet_example PRIVATE SPDLOG_ACTIVE_LEVEL=SPDLOG_LEVEL_DEBUG ASSET_DIR="${EXAMPLE_ASSET_DIR}")