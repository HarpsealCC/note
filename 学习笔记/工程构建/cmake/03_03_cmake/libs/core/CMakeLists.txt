add_library(ImageLite_core STATIC
    src/core.cpp
    src/image.cpp
)

target_include_directories(ImageLite_core
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE ${PROJECT_SOURCE_DIR}/external/stb
)
