find_package(Qt6 REQUIRED COMPONENTS Core)

# 汽车领域包：预留位，格式平移时在此目录追加驱动即可，不改其他代码。
add_library(ps_toolbox_automotive OBJECT
    AutomotivePack.cpp
    AutomotivePack.h
)
target_include_directories(ps_toolbox_automotive PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(ps_toolbox_automotive PUBLIC ps_context)
set_target_properties(ps_toolbox_automotive PROPERTIES AUTOMOC ON POSITION_INDEPENDENT_CODE ON)

# 呈现层（automotive/gui）已删除：老架构 AppContext/Intent 死代码，VSCode minimal 已有对应骨架。
