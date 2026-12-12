add_library(delivery_cli_lib STATIC
    console.cpp
)

target_include_directories(delivery_cli_lib PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(delivery_cli_lib PUBLIC delivery_core delivery_generator)
target_compile_features(delivery_cli_lib PUBLIC cxx_std_17)
delivery_set_warnings(delivery_cli_lib)
delivery_apply_sanitizers(delivery_cli_lib)

add_executable(delivery_cli
    main.cpp
)

target_link_libraries(delivery_cli PRIVATE delivery_cli_lib)
delivery_set_warnings(delivery_cli)
delivery_apply_sanitizers(delivery_cli)
