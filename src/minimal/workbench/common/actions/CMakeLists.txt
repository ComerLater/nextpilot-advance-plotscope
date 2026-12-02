# ps_actions —— MenuId / MenuRegistry
# 源文件按 VSCode 落在 platform/actions/common，本目录只承载该 target 的构建定义。
add_library(ps_actions STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../platform/actions/common/MenuId.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../platform/actions/common/MenuRegistry.cpp
)
target_include_directories(ps_actions PUBLIC ${CMAKE_SOURCE_DIR}/src/minimal)
target_link_libraries(ps_actions PUBLIC ps_foundation Qt6::Core Qt6::Gui)
set_target_properties(ps_actions PROPERTIES AUTOMOC ON)
target_compile_features(ps_actions PUBLIC cxx_std_17)
