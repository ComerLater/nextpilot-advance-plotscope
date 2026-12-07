# ps_persistent_state：状态条目注册表（机制，无流程）。
#
# 各贡献在启动时 registerEntry 一条 PersistentStateEntry（id / version / scope /
# collect / restore），collect() 把全部条目聚合成一份 JSON 文档，restore() 按登记序
# 分发恢复。落盘由宿主调用 minimal 的 IStorageService 完成，本库不碰文件、不管路径。
#
# 层号 L1：只依赖 Qt Core，不认识任何业务类型。
add_library(ps_persistent_state STATIC
    StorageService.cpp
    StorageService.h
)
target_include_directories(ps_persistent_state PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(ps_persistent_state PUBLIC Qt6::Core)
set_target_properties(ps_persistent_state PROPERTIES AUTOMOC ON)
