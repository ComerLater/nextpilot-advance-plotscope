# qwtplot —— 基于 Qwt 7 的单 subplot 承载层 + ADS 页容器。
# 只依赖 Qt Widgets、qwt::core/qwt::plot 与 ads::ads；不认识主题、数据集与 MIME。
# 只在 GUI 侧链接；CLI 不链。

add_library(qwtplot STATIC
    QwtChartItem.cpp QwtChartItem.h
    QwtOverlayItem.cpp QwtOverlayItem.h
    StateColors.h
    QwtSubplotWidget.cpp QwtSubplotWidget.h
    QwtSubplotPage.cpp QwtSubplotPage.h
    QwtSubplotToolbar.cpp QwtSubplotToolbar.h
    QwtSubplotIcons.h
)
target_include_directories(qwtplot PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(qwtplot PUBLIC qwt::core qwt::plot ads::ads Qt6::Widgets Qt6::Gui Qt6::Core Qt6::Svg)
set_target_properties(qwtplot PROPERTIES AUTOMOC ON POSITION_INDEPENDENT_CODE ON)
