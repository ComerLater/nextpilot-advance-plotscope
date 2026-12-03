# ps_workspace_service：WorkspaceService 实现（对位基准 workbench/services/configuration/browser/configurationService.ts）。
add_library(ps_workspace_service STATIC
    browser/configurationService.cpp
    browser/configurationService.h
)
target_include_directories(ps_workspace_service PUBLIC ${CMAKE_SOURCE_DIR}/src/minimal)
target_link_libraries(ps_workspace_service PUBLIC Qt6::Core ps_workspace)
set_target_properties(ps_workspace_service PROPERTIES AUTOMOC ON)
