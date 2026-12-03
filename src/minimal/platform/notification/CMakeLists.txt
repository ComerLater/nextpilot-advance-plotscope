# ps_notification（VSCode platform/notification 对位）：有界通知推送的纯接口层。
# 基准 src/vs/platform/notification/common/notification.ts 只有接口/标识，无实现；
# 实现 notificationService 在 workbench/services/notification（ps_notification_service）。
# 因此这里是 header-only 的 INTERFACE 库：STATIC 空归档在 macOS ar 报
# "no archive members specified"、Windows 不生成空 .lib 触发 LNK1181。
add_library(ps_notification INTERFACE)
target_include_directories(ps_notification INTERFACE ${CMAKE_SOURCE_DIR}/src/minimal)
target_link_libraries(ps_notification INTERFACE Qt6::Core ps_foundation ps_instantiation)
