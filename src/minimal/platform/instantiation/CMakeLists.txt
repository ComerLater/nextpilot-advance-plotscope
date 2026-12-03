# ps_instantiation：服务实例化与发现（对标 VSCode platform/instantiation）。
# registerSingleton / getService：按 id 注册实例，按类型安全取用。
# 纯 Qt Core，无 QObject、无上层依赖，headless 与 GUI 共用。
add_library(ps_instantiation STATIC
    common/instantiationService.cpp
    common/extensions.cpp
    common/instantiation.h
    common/instantiationService.h
    common/ServiceIdentifier.h
    common/extensions.h
)
target_include_directories(ps_instantiation PUBLIC ${CMAKE_SOURCE_DIR}/src/minimal)
target_link_libraries(ps_instantiation PUBLIC Qt6::Core)
set_target_properties(ps_instantiation PROPERTIES AUTOMOC OFF)
