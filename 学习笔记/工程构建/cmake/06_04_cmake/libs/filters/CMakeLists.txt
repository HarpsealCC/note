add_ImageLite_module_func(ImageLite_filters
    src/filters.cpp
)

target_link_libraries(ImageLite_filters
    PUBLIC ImageLite_core
)
