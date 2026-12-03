# ps_dialogs（VSCode platform/dialogs 对位）：headless 对话框接缝的纯接口层。
# 基准 src/vs/platform/dialogs/common/dialogs.ts 只有接口/服务标识，无实现；
# 实现 dialogService 在 workbench/services/dialogs（ps_dialog_service）。
# 因此这里是 header-only 的 INTERFACE 库：
#   - 不能用 STATIC —— 拆分实现后本目录只剩 dialogs.h，空归档在 macOS 的
#     `ar` 报 "no archive members specified"、Windows 不生成空 .lib 触发
#     LNK1181；Linux ar 容忍空归档才让本地误以为绿。
add_library(ps_dialogs INTERFACE)
target_include_directories(ps_dialogs INTERFACE ${CMAKE_SOURCE_DIR}/src/minimal)
target_link_libraries(ps_dialogs INTERFACE Qt6::Core ps_foundation ps_instantiation)
