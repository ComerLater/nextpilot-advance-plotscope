find_package(Qt6 REQUIRED COMPONENTS Core)

# OBJECT 库：保证自注册 TU 一定参与链接（静态库会丢弃未被引用的 TU）。
add_library(ps_contrib_workspace OBJECT
    WorkspaceModule.cpp
    WorkspaceModule.h
)
target_include_directories(ps_contrib_workspace PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(ps_contrib_workspace PUBLIC ps_workbench_actions PRIVATE ps_minimal)
set_target_properties(ps_contrib_workspace PROPERTIES AUTOMOC ON POSITION_INDEPENDENT_CODE ON)

# 呈现层（workspace/gui）已删除：老架构 AppContext/Intent 死代码，VSCode minimal 已有对应骨架。
