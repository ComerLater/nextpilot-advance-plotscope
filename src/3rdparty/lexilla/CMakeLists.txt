# Lexilla 5.6.0（HPND）—— 只 vendored 本产品需要的 Lua / Python lexer + lexlib。
# 上游 src/Lexilla.cxx 静态引用全部 125 个 lexer，裁到两种语言会链接失败，
# 因此不编它：改由 contrib 层的小工厂直接对 lmLua / lmPython 调 LexerModule::Create()。
# lexlib / lexers 源码逐字节保持不变。

file(GLOB LEXILLA_LEXLIB CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/lexlib/*.cxx")
set(LEXILLA_LEXERS
    "${CMAKE_CURRENT_SOURCE_DIR}/lexers/LexLua.cxx"
    "${CMAKE_CURRENT_SOURCE_DIR}/lexers/LexPython.cxx")

add_library(lexilla STATIC ${LEXILLA_LEXLIB} ${LEXILLA_LEXERS})
add_library(lexilla::lexilla ALIAS lexilla)

target_include_directories(lexilla PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/lexlib"
    # ILexer.h / Scintilla.h 来自 Scintilla 核心
    "${CMAKE_CURRENT_SOURCE_DIR}/../scintilla/include")

target_compile_features(lexilla PUBLIC cxx_std_17)

if(MSVC)
    target_compile_options(lexilla PRIVATE /W3 /bigobj)
endif()
