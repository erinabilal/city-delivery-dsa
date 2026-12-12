set(DOCTEST_HEADER "${PROJECT_SOURCE_DIR}/third_party/doctest/doctest.h")
if(NOT EXISTS "${DOCTEST_HEADER}")
    message(FATAL_ERROR
        "doctest header not found at:\n"
        "  third_party/doctest/doctest.h\n"
        "Download the doctest single header and save it at that path.\n"
        "See README.md, section \"doctest\".")
endif()

string(REPLACE "\\" "/" DELIVERY_DEMO_MAP_PATH "${PROJECT_SOURCE_DIR}/data/demo_map.txt")
string(REPLACE "\\" "/" DELIVERY_DEMO_ORDERS_PATH "${PROJECT_SOURCE_DIR}/data/demo_orders.txt")
string(REPLACE "\\" "/" DELIVERY_GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}")
configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/demo_map_path.hpp.in
    ${CMAKE_CURRENT_BINARY_DIR}/demo_map_path.hpp
    @ONLY)

add_executable(delivery_tests
    test_setup.cpp
    test_linked_list.cpp
    test_stack.cpp
    test_queue.cpp
    test_binary_heap.cpp
    test_avl_tree.cpp
    test_city_graph.cpp
    test_orders.cpp
    test_simulation.cpp
    test_generator.cpp
    test_console.cpp
    test_session.cpp
    test_closures.cpp
    test_routes.cpp
    test_end_to_end.cpp
    ${PROJECT_SOURCE_DIR}/wasm/session.cpp
)

target_link_libraries(delivery_tests PRIVATE delivery_core delivery_cli_lib)

# SYSTEM: warnings from the vendored header are not our code.
target_include_directories(delivery_tests SYSTEM PRIVATE
    ${PROJECT_SOURCE_DIR}/third_party/doctest
)
target_include_directories(delivery_tests PRIVATE
    ${CMAKE_CURRENT_BINARY_DIR}
    ${PROJECT_SOURCE_DIR}/wasm
)

delivery_set_warnings(delivery_tests)

# Configured with -DDELIVERY_SANITIZE=ON. Templates are compiled into this
# executable, so the sanitizers see the containers.
if(DELIVERY_SANITIZE)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(delivery_tests PRIVATE
            -fsanitize=address,undefined
            -fno-omit-frame-pointer
            -fno-sanitize-recover=undefined)
        target_link_options(delivery_tests PRIVATE
            -fsanitize=address,undefined)
    else()
        message(FATAL_ERROR "DELIVERY_SANITIZE requires GCC or Clang.")
    endif()
endif()

add_test(NAME delivery_tests COMMAND delivery_tests)
