find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets)

# ps_uischema_widgets：uischema 的呈现面（参数表单渲染）。
# 契约与 metadata（ParamSpec / FormSchema / SchemaEngine / Selection）
# 已按分层归位 src/plotscope/dataengine/common/uischema（ps_uischema），本目录只留 UI 这一半。
add_library(ps_uischema_widgets STATIC
    QtFieldRenderer.cpp
    QtFieldRenderer.h
)
target_include_directories(ps_uischema_widgets PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(ps_uischema_widgets PUBLIC ps_uischema Qt6::Widgets)
set_target_properties(ps_uischema_widgets PROPERTIES AUTOMOC ON)
