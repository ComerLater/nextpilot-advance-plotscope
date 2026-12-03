# ps_views —— ViewsRegistry / ViewProviderRegistry / EditorResolverService / ViewContainerLocation
# 本目录对位 VSCode workbench/common/views.ts 模块；C++ 一类一对 .h/.cpp，
# 故落在同名目录，属合理拆分，不代表 VSCode 存在同名子目录。
# 对位基准三个独立 registry/service（无聚合 facade）：声明在此、provider 在此、
# editor resolver 在 services/editor/browser，各自独立注册为 DI 服务。
add_library(ps_views STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/../views.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../views.h
    ${CMAKE_CURRENT_SOURCE_DIR}/../../services/editor/browser/editorResolverService.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../services/editor/browser/editorResolverService.h
)
target_include_directories(ps_views PUBLIC ${CMAKE_SOURCE_DIR}/src/minimal)
target_link_libraries(ps_views PUBLIC ps_contributions ps_actions ps_commands ps_foundation Qt6::Core)
target_compile_features(ps_views PUBLIC cxx_std_17)
