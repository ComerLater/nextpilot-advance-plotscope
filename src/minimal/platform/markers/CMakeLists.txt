find_package(Qt6 REQUIRED COMPONENTS Core)

# ps_markers：VSCode platform/markers/common 的 MarkerSeverity 契约对位（markers.ts:62）。
# 纯枚举 + level 映射，无 Widgets/业务依赖，headless 安全。
add_library(ps_markers STATIC
    common/markers.cpp
    common/markers.h
)
target_include_directories(ps_markers PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(ps_markers PUBLIC Qt6::Core)
