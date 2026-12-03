# ps_notification（VSCode platform/notification 对位）：有界通知推送。
add_library(ps_notification STATIC
    common/notification.cpp
    common/notification.h
)
target_include_directories(ps_notification PUBLIC ${CMAKE_SOURCE_DIR}/src/minimal)
target_link_libraries(ps_notification PUBLIC Qt6::Core ps_foundation ps_instantiation)
set_target_properties(ps_notification PROPERTIES AUTOMOC ON)
