# ps_language_service —— ILanguageService 最小面
# （对位基准 `vs/workbench/services/language/common/languageService.ts` 的
#  WorkbenchLanguageService + `vs/editor/common/services/languageService.ts`）。
#
# 只覆盖 W50-5 需要的三件事：contributes.languages 注册、路径/首行 → languageId、
# files.associations 用户关联覆盖。不引入 LSP / tokenization / diagnostics。
# 服务在 workbench.common.main.cpp 注册（Eager，对位基准 InstantiationType.Eager）。
add_library(ps_language_service STATIC
    languageService.cpp
    languageService.h
)
target_include_directories(ps_language_service PUBLIC ${CMAKE_SOURCE_DIR}/src/minimal)
# ILanguageContribution 来自 ps_contributions；IConfigurationService 契约头来自 ps_configuration。
target_link_libraries(ps_language_service PUBLIC
    ps_contributions ps_instantiation ps_foundation ps_configuration Qt6::Core)
target_compile_features(ps_language_service PUBLIC cxx_std_17)
set_target_properties(ps_language_service PROPERTIES AUTOMOC OFF)
