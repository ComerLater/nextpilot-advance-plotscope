# ps_context：摄取流程库（读字节 → 扇出解析器 → 落库），属于数据获取功能，不是机制。
#
#   IngestOrchestrator   一次摄取的编排：打开字节源、建绑定、循环读、收尾；宿主策略
#                        （表名映射 / 按源指纹复用缓存 / 稳定 dataset id）也在这一层
#   IngestPipeline       通道表与批接收端：扇出而非分流、实例隔离、产出隔离
#
# 格式知识在解析器（common/parse 的 ParserService + SPI），本库只认字节（common/inlet 的 IInlet），
# 不认识具体格式，也不认识字节的具体来路（文件/流都由入口自己管）。
# 目标名沿用 ps_context（不改名以免牵动几十处链接），语义即"摄取上下文"。
# 编排放自己的依赖声明：入口家族里的 UDP/TCP 需要 Network。
find_package(Qt6 REQUIRED COMPONENTS Core Network)

add_library(ps_context STATIC
    IngestOrchestrator.cpp
    IngestOrchestrator.h
    IngestPipeline.cpp
    IngestPipeline.h
    # 内置入口/出口类型登记（组合方登记，机制层不认识具体实现）；headless 也编。
    ByteIoRegistrations.cpp
    ByteIoRegistrations.h
)
target_include_directories(ps_context PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(ps_context PUBLIC ps_dataset ps_parser_core ps_inlet ps_outlet ps_business_registry Qt6::Core Qt6::Network)
set_target_properties(ps_context PROPERTIES AUTOMOC ON)
