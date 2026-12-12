# ps_accessibility（VSCode platform/accessibility 对位）：IAccessibilityService 契约层。
# 基准 common/accessibility.ts 是接口 + 标识，无实现；这里 header-only 的 INTERFACE 库
# （STATIC 空归档在 macOS ar 报 "no archive members specified"、Windows 不生成空 .lib 触发 LNK1181）。
add_library(ps_accessibility INTERFACE)
target_include_directories(ps_accessibility INTERFACE ${CMAKE_SOURCE_DIR}/src/minimal)
target_link_libraries(ps_accessibility INTERFACE Qt6::Core ps_foundation ps_instantiation)

# ps_accessibility_service：browser/accessibilityService.ts 的 C++ 实现（配置驱动四开关 + 三事件）。
# 与 ps_notification_service 同构（platform 契约 + workbench/browser 实现拆库）。
add_library(ps_accessibility_service STATIC
    browser/accessibilityService.cpp
    browser/accessibilityService.h
)
target_include_directories(ps_accessibility_service PUBLIC ${CMAKE_SOURCE_DIR}/src/minimal)
target_link_libraries(ps_accessibility_service PUBLIC ps_accessibility ps_configuration Qt6::Core)
set_target_properties(ps_accessibility_service PROPERTIES AUTOMOC ON POSITION_INDEPENDENT_CODE ON)
