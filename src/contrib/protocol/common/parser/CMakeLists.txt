# ps_parser：协议包自用的消息解析门面（含 IMessageParser → ParamSpec/uischema）。
#
# 只剩协议编辑器这半边：IMessageParser / DecodedFrame / ps_message_parser_spi.h。
# 格式解析器的注册机制与 SPI 已在 contrib/common/parse（ps_parser_core），本 target 依赖它。
#
# IMessageParser 依赖 ps_uischema（L1，但经 MenuIcons 连带 L3 theme）；
# 工作台模式没有任何 target 消费完整版（协议页贡献链的是 ps_protocol，数据摄取走
# ps_parser_core），故工作台模式不定义 ps_parser，避免吞 uischema 依赖链。
if(NOT PS_WORKBENCH_ONLY)
  add_library(ps_parser STATIC
      src/IMessageParser.cpp
      include/DecodedFrame.h
      include/IMessageParser.h
      include/ps_message_parser_spi.h
  )
  target_include_directories(ps_parser PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_link_libraries(ps_parser PUBLIC ps_parser_core ps_uischema)
endif()
