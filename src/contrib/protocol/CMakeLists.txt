find_package(Qt6 REQUIRED COMPONENTS Core)

# 协议器官（headless）：只声明协议页的 UI 入口（纯数据 UiAction），
# 对话框由外壳按 id 特判，核心逻辑在协议库。OBJECT 库保证自注册 TU 参与链接。
add_library(ps_contrib_protocol OBJECT
    ProtocolModule.cpp ProtocolModule.h
    ProtocolIntentHandler.cpp ProtocolIntentHandler.h)
target_include_directories(ps_contrib_protocol PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
# 直接链协议逻辑库：模块的 op 实现就是库能力的薄封装，不另存一份逻辑。
target_link_libraries(ps_contrib_protocol PUBLIC ps_workbench_actions ps_context ps_protocol Qt6::Core PRIVATE ps_minimal)
set_target_properties(ps_contrib_protocol PROPERTIES AUTOMOC ON POSITION_INDEPENDENT_CODE ON)

# 协议 UI（protocol/gui）已删除：老架构 AppContext/Intent 死代码，VSCode minimal 已有对应骨架。
