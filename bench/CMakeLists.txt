add_executable(delivery_bench
    main.cpp
)

target_link_libraries(delivery_bench PRIVATE delivery_core delivery_generator)
target_include_directories(delivery_bench PRIVATE
    ${PROJECT_SOURCE_DIR}/core
    ${PROJECT_SOURCE_DIR}/tools
)
delivery_set_warnings(delivery_bench)
delivery_apply_sanitizers(delivery_bench)
