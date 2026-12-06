# ps_context：数据摄取逻辑库（工作台模式回编）。
#
# 只编不依赖已删 SettingsStore/Intent/AppContext 的可编类：
#   - IngestOrchestrator / IngestPipeline：读字节 → 扇出解析器 → 落库 Dataset
#   - ParserCatalog：后缀/嗅探 → 解析器 id（宿主门面，模块不直连 ParserService）
#   - StorageService / WorkspacePreset / DerivedSeriesStore：结构化状态与派生序列
# 死符号类（ScriptFacade/ChannelTransformConfig/WorkspaceDataConfig）物理删除，不在此列。
#
# 层号 L1（见 tools/ci/architecture_contract.py LAYER_EXACT["ps_context"]）：
# 只依赖同层 ps_dataset / ps_parser_core / ps_business_registry + Qt Core，不碰骨架业务类型。
add_library(ps_context STATIC
    IngestOrchestrator.cpp
    IngestOrchestrator.h
    IngestPipeline.cpp
    IngestPipeline.h
    ParserCatalog.cpp
    ParserCatalog.h
    StorageService.cpp
    StorageService.h
    WorkspacePreset.cpp
    WorkspacePreset.h
    DerivedSeriesStore.cpp
    DerivedSeriesStore.h
)
target_include_directories(ps_context PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(ps_context PUBLIC ps_dataset ps_parser_core ps_business_registry Qt6::Core)
set_target_properties(ps_context PROPERTIES AUTOMOC ON)
