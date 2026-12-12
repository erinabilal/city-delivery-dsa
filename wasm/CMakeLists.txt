# One JS file the page loads with a relative path. The wasm bytes are inside
# that file so a static server does not need a second request.
add_executable(delivery_web
    bindings.cpp
    session.cpp
)

target_link_libraries(delivery_web PRIVATE delivery_core delivery_generator)
delivery_set_warnings(delivery_web)

target_link_options(delivery_web PRIVATE
    --bind
    -sMODULARIZE=1
    -sEXPORT_NAME=createDeliveryModule
    -sALLOW_MEMORY_GROWTH=1
    -sSINGLE_FILE=1
    -sENVIRONMENT=web
    -sEXIT_RUNTIME=0
    -O2
)

set_target_properties(delivery_web PROPERTIES
    OUTPUT_NAME "delivery"
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_SOURCE_DIR}/web"
)
