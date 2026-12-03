# ps_dialog_service：headless 默认对话框实现（对位基准 workbench/services/dialogs/common/dialogService.ts）。
add_library(ps_dialog_service STATIC
    common/dialogService.cpp
    common/dialogService.h
)
target_include_directories(ps_dialog_service PUBLIC ${CMAKE_SOURCE_DIR}/src/minimal)
target_link_libraries(ps_dialog_service PUBLIC Qt6::Core ps_dialogs)
set_target_properties(ps_dialog_service PROPERTIES AUTOMOC OFF)
