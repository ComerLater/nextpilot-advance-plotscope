# ps_dialogs（VSCode platform/dialogs 对位）：headless 对话框接缝。
add_library(ps_dialogs STATIC
    common/dialogs.cpp
    common/dialogs.h
)
target_include_directories(ps_dialogs PUBLIC ${CMAKE_SOURCE_DIR}/src/minimal)
target_link_libraries(ps_dialogs PUBLIC Qt6::Core ps_foundation ps_instantiation)
set_target_properties(ps_dialogs PROPERTIES AUTOMOC OFF)
