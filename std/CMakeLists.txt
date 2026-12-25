add_library(Keptech_Std STATIC)
add_library(keptech::std ALIAS Keptech_Std)
KT_SETUP_TARGET(Keptech_Std)

target_sources(Keptech_Std
   PUBLIC
    FILE_SET HEADERS
    BASE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}"
)

target_link_libraries(Keptech_Std PUBLIC keptech::deps)

add_subdirectory(keptech/std)