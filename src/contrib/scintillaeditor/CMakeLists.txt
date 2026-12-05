find_package(Qt6 REQUIRED COMPONENTS Core Widgets)

# 普通 Workbench Contribution：Scintilla 文本编辑器（Lua/Python 高亮 + 折叠 + 缩进）。
# 只链 ps_minimal 公开面 + vendored 内核 + Qt，不链外壳实现。
add_library(ps_contrib_scintillaeditor OBJECT
    ScintillaEditorContribution.cpp
    ScintillaEditorContribution.h
    ScintillaEditorProvider.cpp
    ScintillaEditorProvider.h
    ScintillaEditorWidget.cpp
    ScintillaEditorWidget.h
    ScintillaFindWidget.cpp
    ScintillaFindWidget.h
    ScintillaLexerFactory.cpp
    ScintillaLexerFactory.h
)
target_include_directories(ps_contrib_scintillaeditor PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/src/contrib/common/include
)
target_link_libraries(ps_contrib_scintillaeditor PUBLIC
    ps_minimal scintilla::scintilla lexilla::lexilla Qt6::Widgets Qt6::Core)
set_target_properties(ps_contrib_scintillaeditor PROPERTIES AUTOMOC ON POSITION_INDEPENDENT_CODE ON)
