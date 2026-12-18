if(NOT WIN32)
    return()
endif()

add_executable(delivery_gui WIN32
    main.cpp
)

target_link_libraries(delivery_gui PRIVATE
    delivery_core
    delivery_generator
)

delivery_set_warnings(delivery_gui)
delivery_apply_sanitizers(delivery_gui)
