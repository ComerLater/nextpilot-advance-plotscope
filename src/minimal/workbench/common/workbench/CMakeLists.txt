# ps_workbench_common INTERFACE —— 契约面（只开抽象接口头）
# 头文件平铺在本目录，INTERFACE include 根指向本目录，短路径 #include "ICommands.h" 可直接解析。
add_library(ps_workbench_common INTERFACE)
target_include_directories(ps_workbench_common INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(ps_workbench_common INTERFACE
    ps_instantiation ps_commands ps_actions ps_contributions ps_views ps_foundation ps_configuration ps_log ps_statusbar Qt6::Core)
target_compile_features(ps_workbench_common INTERFACE cxx_std_17)
