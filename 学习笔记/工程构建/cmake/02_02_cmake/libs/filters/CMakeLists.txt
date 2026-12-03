add_library(ImageLite_filters STATIC
    src/filters.cpp
)

target_include_directories(ImageLite_filters
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(ImageLite_filters
    PUBLIC ImageLite_core
)
