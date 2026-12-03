find_package(Qt6 REQUIRED COMPONENTS Core)

# dataset 器官（DataModule）：headless，只链 Qt Core。
# 原功能专属视图 dataset/gui（DataManagerPanel 等）已删除——老架构 AppContext/Intent
# 死代码，VSCode minimal 已有对应骨架。

# OBJECT 库：自注册依赖 TU 静态对象的构造函数；静态库会丢弃未被引用的
# 目标文件，导致注册静默失效（见 AGENTS.md 硬线 #6）。
add_library(ps_contrib_dataset OBJECT DataModule.cpp DataModule.h)
target_include_directories(ps_contrib_dataset PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(ps_contrib_dataset PUBLIC ps_workbench_actions PRIVATE ps_minimal)
set_target_properties(ps_contrib_dataset PROPERTIES AUTOMOC ON POSITION_INDEPENDENT_CODE ON)

# 表格查看模型（2.2.2）：纯 QtCore，懒加载分页。独立静态库——
# ps_contrib_dataset_gui 链它出视图，headless 测试（ps_test_data_table）也只链它，
# 不必拖 Widgets。无自注册，STATIC 不受硬线 #6 约束。
add_library(ps_data_tablemodel STATIC DataTableModel.cpp DataTableModel.h)
target_include_directories(ps_data_tablemodel PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(ps_data_tablemodel PUBLIC ps_dataset Qt6::Core)
set_target_properties(ps_data_tablemodel PROPERTIES AUTOMOC ON POSITION_INDEPENDENT_CODE ON)

# 呈现层（dataset/gui）已删除：老架构 AppContext/Intent 死代码，VSCode minimal 已有对应骨架。
