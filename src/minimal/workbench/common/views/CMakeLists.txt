# ps_views —— ViewRegistry / ViewsRegistry / ViewProviderRegistry / EditorResolverService / ViewContainerLocation
add_library(ps_views STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/ViewRegistry.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ViewsRegistry.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ViewProviderRegistry.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/EditorResolverService.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ViewContainerLocation.cpp
)
target_include_directories(ps_views PUBLIC ${CMAKE_SOURCE_DIR}/src/minimal)
target_link_libraries(ps_views PUBLIC ps_contributions ps_actions ps_commands ps_foundation Qt6::Core)
target_compile_features(ps_views PUBLIC cxx_std_17)
