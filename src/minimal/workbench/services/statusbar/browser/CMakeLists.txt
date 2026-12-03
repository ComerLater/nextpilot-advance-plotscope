find_package(Qt6 REQUIRED COMPONENTS Core)

# ps_statusbar：VSCode workbench/services/statusbar/browser 的 IStatusbarService 接口层。
# 基准该目录只有 statusbar.ts（接口），StatusbarService 实现已并进
# workbench/browser/parts/statusbar 的 StatusbarPart。因此这里是纯接口 INTERFACE 库：
# STATIC 空归档在 macOS ar 报 "no archive members specified"、Windows 不生成空 .lib
# 触发 LNK1181。include 根保持原 CMAKE_CURRENT_SOURCE_DIR，不改头文件解析语义。
add_library(ps_statusbar INTERFACE)
target_include_directories(ps_statusbar INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(ps_statusbar INTERFACE Qt6::Core ps_workbench_common ps_actions ps_contributions ps_views ps_foundation)
