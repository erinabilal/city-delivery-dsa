set(DOCTEST_HEADER "${PROJECT_SOURCE_DIR}/third_party/doctest/doctest.h")
if(NOT EXISTS "${DOCTEST_HEADER}")
    message(FATAL_ERROR
        "doctest header not found at:\n"
        "  third_party/doctest/doctest.h\n"
        "Place the doctest single header at that path.")
endif()

string(REPLACE "\\" "/" DELIVERY_GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}")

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
    test_closures.cpp
    test_routes.cpp
    test_end_to_end.cpp
)

target_link_libraries(delivery_tests PRIVATE delivery_core delivery_cli_lib)

# SYSTEM: warnings from the vendored header are not our code.
target_include_directories(delivery_tests SYSTEM PRIVATE
    ${PROJECT_SOURCE_DIR}/third_party/doctest
)
target_compile_definitions(delivery_tests PRIVATE
    "DELIVERY_GENERATED_DIR=\"${DELIVERY_GENERATED_DIR}\""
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
