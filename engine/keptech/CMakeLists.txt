add_subdirectory(components)
add_subdirectory(gltf)
add_subdirectory(graph)
add_subdirectory(passes)
add_subdirectory(physics)
add_subdirectory(render)

target_sources(Keptech
  PRIVATE
    FILE_SET internalHeaders
    TYPE HEADERS
  PRIVATE
    buffers.cpp
    envMap.cpp
    imageFile.cpp
    input.cpp
    ktxImageFile.cpp
    main.cpp
    material.cpp
    scene.cpp
    stbCubeImageFile.cpp
    stbImageFile.cpp
)
