cmake_minimum_required(VERSION 3.20)

project(CityDelivery
    VERSION 0.1.0
    DESCRIPTION "City-wide package delivery and routing simulation"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# A single-config generator such as Make needs an explicit build type.
# Debug keeps assertions and sanitizer builds straightforward in later steps.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

# Applied to our own targets. Third-party headers are marked SYSTEM so these
# flags stay pointed at this project.
function(delivery_set_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive-)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

# Turn on with -DDELIVERY_SANITIZE=ON. Use a separate build directory from
# a normal build so the instrumented objects are not mixed in.
option(DELIVERY_SANITIZE "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

# Applied to executables and libraries compiled in this step and later.
# core/ and tests/ keep their own copies so those targets stay as they are.
function(delivery_apply_sanitizers target)
    if(DELIVERY_SANITIZE)
        if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
            target_compile_options(${target} PRIVATE
                -fsanitize=address,undefined
                -fno-omit-frame-pointer
                -fno-sanitize-recover=undefined)
            target_link_options(${target} PRIVATE
                -fsanitize=address,undefined)
        else()
            message(FATAL_ERROR "DELIVERY_SANITIZE requires GCC or Clang.")
        endif()
    endif()
endfunction()

if(NOT EMSCRIPTEN)
    add_subdirectory(bench)
endif()

if(EMSCRIPTEN)
    # The engine throws on bad input. Emscripten leaves exceptions off unless asked.
    add_compile_options(-fexceptions)
    add_link_options(-fexceptions)
endif()

add_subdirectory(core)
add_subdirectory(tools)
add_subdirectory(cli)
if(EMSCRIPTEN)
    add_subdirectory(wasm)
endif()

include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
