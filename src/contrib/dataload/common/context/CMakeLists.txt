# ps_context：数据摄取逻辑库（工作台模式回编）。
#
# 只编不依赖已删 SettingsStore/Intent/AppContext 的可编类：
#   - IngestOrchestrator / IngestPipeline：读字节 → 扇出解析器 → 落库 Dataset
#   - ParserCatalog：后缀/嗅探 → 解析器 id（宿主门面，模块不直连 ParserService）
#   - DerivedSeriesStore：派生序列（data.derive.* 只读结果宿主）
# 死符号类（ScriptFacade/ChannelTransformConfig/WorkspaceDataConfig）与零消费端的
# StorageService / WorkspacePreset 已物理删除；工作区落盘走 QSettings，不在此库。
#
# 层号 L1（见 tools/ci/architecture_contract.py LAYER_EXACT["ps_context"]）：
# 只依赖同层 ps_dataset / ps_parser_core + Qt Core，不碰骨架业务类型。
add_library(ps_context STATIC
    IngestOrchestrator.cpp
    IngestOrchestrator.h
    IngestPipeline.cpp
    IngestPipeline.h
    ParserCatalog.cpp
    ParserCatalog.h
    DerivedSeriesStore.cpp
    DerivedSeriesStore.h
)
target_include_directories(ps_context PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(ps_context PUBLIC ps_dataset ps_parser_core ps_recording Qt6::Core Qt6::Network)
set_target_properties(ps_context PROPERTIES AUTOMOC ON)
