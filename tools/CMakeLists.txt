add_library(delivery_generator STATIC
    generator.cpp
)

target_include_directories(delivery_generator PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_compile_features(delivery_generator PUBLIC cxx_std_17)
delivery_set_warnings(delivery_generator)
delivery_apply_sanitizers(delivery_generator)

add_executable(generate_city
    main.cpp
)

target_link_libraries(generate_city PRIVATE delivery_generator)
delivery_set_warnings(generate_city)
delivery_apply_sanitizers(generate_city)
