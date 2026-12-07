find_package(Qt6 REQUIRED COMPONENTS Core Widgets)

if(NOT TARGET lua::lua)
    message(FATAL_ERROR "缺少 lua::lua 目标：主工程 CMakeLists.txt 需要先引入 3rdparty/lua")
endif()

# 普通 Workbench Contribution：脚本调试（VSCode debug 命令）+ LuaEngine。
# .lua 编辑器由 Scintilla contribution 独占（priority 20），旧 LuaEditorWidget/Provider
# 与重复的 ScriptingContribution 已删除；旧 batch/python/filter/marker/transform
# 业务文件不参与本 target。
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
set_target_properties(ps_contrib_scripting PROPERTIES AUTOMOC ON POSITION_INDEPENDENT_CODE ON)
