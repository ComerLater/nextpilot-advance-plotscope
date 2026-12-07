# ps_parser_core：格式解析器的注册机制与契约（common 的 parse 半边）。
#
# 与 minimal 的命令注册表同性质：只管「谁可以当解析器、怎么登记、宿主怎么按后缀/嗅探
# 找到它」，不认识任何具体格式。csv / ulg / blf / mdf / rosbag2 等由各模块在
# toolbox 侧用 PS_REGISTER_PARSER 注册进来（例：toolbox/autopilot/UlogFormatParser.cpp）。
#
# 只含不依赖 uischema 的部分：
#   ParserService  —— 进程内唯一注册表 + PS_REGISTER_PARSER 自注册宏（含插件发现）
#   ps_parser_spi.h—— 纯 C ABI 的 PsParserInfo / PsParserVtable / ABI 版本闸门
#   Domain         —— 解析器吐出的批结构（列/值类型，与 Rust ps_dataset_append_frame 同构）
#   ParserCatalog  —— 宿主侧查表门面（后缀/pattern → 解析器 id，冻结快照）
# 依赖 foundation(Result) + business_registry(Registry)，headless 可用，不碰 L3。
add_library(ps_parser_core STATIC
    src/ParserService.cpp
    src/Domain.cpp
    src/ParserCatalog.cpp
    include/ParserService.h
    include/Domain.h
    include/ParserCatalog.h
    include/ps_parser_spi.h
)
target_include_directories(ps_parser_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(ps_parser_core PUBLIC Qt6::Core ps_foundation ps_business_registry)
