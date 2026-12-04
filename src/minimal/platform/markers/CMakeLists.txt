find_package(Qt6 REQUIRED COMPONENTS Core)

# ps_markers：VSCode platform/markers/common 契约对位。
# markers.h = MarkerSeverity（markers.ts:62）；markerService.h = IMarkerService/MarkerService
# （markerService.ts:161）。纯数据 + Qt Core QObject 信号（代 Event），无 Widgets/业务依赖，headless 安全。
add_library(ps_markers STATIC
    common/markers.cpp
    common/markers.h
    common/markerService.cpp
    common/markerService.h
)
target_include_directories(ps_markers PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/../..
    ${CMAKE_CURRENT_SOURCE_DIR}/..
)
target_link_libraries(ps_markers PUBLIC Qt6::Core)
set_target_properties(ps_markers PROPERTIES AUTOMOC ON)
