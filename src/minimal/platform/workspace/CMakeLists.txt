# ps_workspace（VSCode platform/workspace 对位）：工作区只读上下文的纯接口层。
# 基准 src/vs/platform/workspace/common/workspace.ts 只有接口/标识，无实现；
# 实现 WorkspaceService 在 workbench/services/configuration/browser（configurationService）。
# 因此这里是 header-only 的 INTERFACE 库：STATIC 空归档在 macOS ar 报
# "no archive members specified"、Windows 不生成空 .lib 触发 LNK1181。
add_library(ps_workspace INTERFACE)
target_include_directories(ps_workspace INTERFACE ${CMAKE_SOURCE_DIR}/src/minimal)
target_link_libraries(ps_workspace INTERFACE Qt6::Core ps_foundation ps_instantiation)
