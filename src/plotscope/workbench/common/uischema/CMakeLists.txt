find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets)

# ps_uischema_widgets：参数表单/属性面板的 Qt 渲染件。
# MenuIcons.cpp 用 WorkbenchThemeService::themeColor 取主题色（符号在 ps_workbench_theme），
# 这也决定了它归工作台层而不是 dataset 层。
add_library(ps_uischema_widgets STATIC
    src/QtFieldRenderer.cpp
    include/QtFieldRenderer.h
    src/MenuIcons.cpp
    include/MenuIcons.h
)
target_include_directories(ps_uischema_widgets PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(ps_uischema_widgets PUBLIC ps_uischema ps_workbench_theme Qt6::Widgets)
set_target_properties(ps_uischema_widgets PROPERTIES AUTOMOC ON)
