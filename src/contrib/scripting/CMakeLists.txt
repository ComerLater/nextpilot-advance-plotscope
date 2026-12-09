find_package(Qt6 REQUIRED COMPONENTS Core Widgets)

if(NOT TARGET lua::lua)
    message(FATAL_ERROR "缺少 lua::lua 目标：主工程 CMakeLists.txt 需要先引入 3rdparty/lua")
endif()

# 普通 Workbench Contribution：脚本调试（VSCode debug 命令）+ LuaEngine。
# .lua 编辑器由 Scintilla contribution 独占（priority 20），旧 LuaEditorWidget/Provider
# 与重复的 ScriptingContribution 已删除。
# FilterEngine/MarkerEngine/FilterCatalogue/LuaScriptLibrary/PythonBridge 是有价值的运行期
# 机制（DataExplorerContribution 等活跃代码消费），此前被误剔除出构建；全量模式打开后补回。
# 旧 BatchRunner 依赖已删 Intent/ScriptFacade，属死代码，已删除。

# FilterCatalogue 的 bundledBuiltinFiltersSource() 由 resources/BundledFilters.cpp.in 生成：
# 把 12 个内置 Luau 过滤器内嵌成 raw string。此前生成规则从未接入构建（模板/idle 源都在），
# 导致 FilterCatalogue 编回来后链接缺符号。configure_file 规则补齐。
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/resources/builtin_filters.luau" _ps_bundled_filters_luau)
set(BUNDLED_FILTERS_LUA "${_ps_bundled_filters_luau}")
configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/resources/BundledFilters.cpp.in"
    "${CMAKE_CURRENT_BINARY_DIR}/BundledFilters.cpp" @ONLY)

add_library(ps_contrib_scripting OBJECT
    ScriptDebugContribution.cpp
    ScriptDebugContribution.h
    ScriptCliContribution.cpp
    LuaEngine.cpp
    LuaEngine.h
)
target_include_directories(ps_contrib_scripting PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/src/contrib/common/include
)
target_link_libraries(ps_contrib_scripting PUBLIC ps_minimal lua::lua Qt6::Widgets Qt6::Core)

# 以下机制只在全量模式编：LuaScriptLibrary.h 依赖 Transform.h（ps_uischema），而工作台
# 模式不编 contrib/common（无 uischema）。工作台模式保持 LuaEngine + 调试贡献的最小闭包。
if(NOT PS_WORKBENCH_ONLY)
    target_sources(ps_contrib_scripting PRIVATE
        FilterEngine.cpp
        FilterEngine.h
        FilterCatalogue.cpp
        FilterCatalogue.h
        MarkerEngine.cpp
        MarkerEngine.h
        LuaScriptLibrary.cpp
        LuaScriptLibrary.h
        PythonBridge.cpp
        PythonBridge.h
        ${CMAKE_CURRENT_BINARY_DIR}/BundledFilters.cpp
    )
    # ps_uischema 提供 Transform.h，在 L4_ALLOWED 白名单。
    target_link_libraries(ps_contrib_scripting PUBLIC ps_uischema)
endif()
set_target_properties(ps_contrib_scripting PROPERTIES AUTOMOC ON POSITION_INDEPENDENT_CODE ON)
