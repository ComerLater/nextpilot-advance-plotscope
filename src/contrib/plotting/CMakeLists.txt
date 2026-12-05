find_package(Qt6 REQUIRED COMPONENTS Core Widgets Gui)

# 绘图文档逻辑库：PlotDocument 的 JSON 结构，纯 Qt Core。
# 绘图页贡献用它读写 *.psplot，不依赖数据集门面或意图层。
add_library(ps_plot STATIC PlotDocument.cpp PlotDocument.h)
target_include_directories(ps_plot PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(ps_plot PUBLIC Qt6::Core)
set_target_properties(ps_plot PROPERTIES AUTOMOC ON POSITION_INDEPENDENT_CODE ON)

# fastplot 绘图库：只依赖 Qt Widgets，绘图页贡献与画布预览共用。
add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/common/chart/fastplot" "${CMAKE_CURRENT_BINARY_DIR}/common/chart/fastplot")

# 绘图页：普通 Workbench Contribution，声明 customEditor 并注册 provider。
# 只链 ps_minimal 公开面 + ps_plot + fastplot，不链外壳实现、不链意图层与数据集门面。
add_library(ps_contrib_plot OBJECT
    PlotCliContribution.cpp
    PlotEditorContribution.cpp PlotEditorContribution.h
    PlotEditorProvider.cpp PlotEditorProvider.h
    PlotEditorWidget.cpp PlotEditorWidget.h
    PlaybackEngine.cpp PlaybackEngine.h
    TimelineWidget.cpp TimelineWidget.h
    ViewState.cpp ViewState.h
    GridPickPopup.cpp GridPickPopup.h
)
target_include_directories(ps_contrib_plot PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(ps_contrib_plot PUBLIC ps_minimal ps_plot fastplot Qt6::Widgets Qt6::Core PRIVATE ps_minimal)
set_target_properties(ps_contrib_plot PROPERTIES AUTOMOC ON POSITION_INDEPENDENT_CODE ON)
