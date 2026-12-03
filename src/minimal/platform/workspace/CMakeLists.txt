# ps_workspace（VSCode platform/workspace 对位）：工作区只读上下文。
add_library(ps_workspace STATIC
    common/workspace.cpp
    common/workspace.h
)
target_include_directories(ps_workspace PUBLIC ${CMAKE_SOURCE_DIR}/src/minimal)
target_link_libraries(ps_workspace PUBLIC Qt6::Core ps_foundation ps_instantiation)
set_target_properties(ps_workspace PROPERTIES AUTOMOC ON)
