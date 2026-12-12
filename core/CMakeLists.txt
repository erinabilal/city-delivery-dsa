# The engine is a static library. Headers for the containers stay inline
# because they are templates; city_graph.cpp is the first translation unit.
add_library(delivery_core STATIC
    city_graph.cpp
    order_book.cpp
    simulation.cpp
)

target_include_directories(delivery_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_compile_features(delivery_core PUBLIC cxx_std_17)
delivery_set_warnings(delivery_core)

# city_graph.cpp is not part of the test binary, so the sanitizers have to be
# on this library or they never see the searches.
if(DELIVERY_SANITIZE)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(delivery_core PRIVATE
            -fsanitize=address,undefined
            -fno-omit-frame-pointer
            -fno-sanitize-recover=undefined)
        target_link_options(delivery_core PUBLIC
            -fsanitize=address,undefined)
    else()
        message(FATAL_ERROR "DELIVERY_SANITIZE requires GCC or Clang.")
    endif()
endif()
