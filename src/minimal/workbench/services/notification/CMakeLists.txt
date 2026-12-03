# ps_notification_service：默认通知服务实现（对位基准 workbench/services/notification/common/notificationService.ts）。
add_library(ps_notification_service STATIC
    common/notificationService.cpp
    common/notificationService.h
)
target_include_directories(ps_notification_service PUBLIC ${CMAKE_SOURCE_DIR}/src/minimal)
target_link_libraries(ps_notification_service PUBLIC Qt6::Core ps_notification)
set_target_properties(ps_notification_service PROPERTIES AUTOMOC ON)
