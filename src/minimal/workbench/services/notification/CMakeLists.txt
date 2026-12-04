# ps_notification_service：通知服务实现（对位基准 workbench/services/notification/common/notificationService.ts）。
# 含 NotificationsModel / NotificationViewItem（对位 workbench/common/notifications.ts）——服务持队的模型，同属实现面。
add_library(ps_notification_service STATIC
    common/notificationService.cpp
    common/notificationService.h
    ../../common/notifications.cpp
    ../../common/notifications.h
)
target_include_directories(ps_notification_service PUBLIC ${CMAKE_SOURCE_DIR}/src/minimal)
target_link_libraries(ps_notification_service PUBLIC Qt6::Core ps_notification ps_storage)
set_target_properties(ps_notification_service PROPERTIES AUTOMOC ON)
