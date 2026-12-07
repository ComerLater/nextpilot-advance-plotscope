# ps_inlet：字节入口契约与实现家族（common 的 inlet 半边）。
#
# 「原始字节从哪进来」只有这一个接口：文件、UDP、TCP、串口都实现它，解析器只是它的下游。
#   文件是"拉"，实时源是"推"；StreamInlet 做 push→pull 转换，所以 live 不必另立契约。
#
# 每一类一个实现文件，本头与实现都不认识业务，也不认识 parse/outlet：
#   IInlet.hpp       契约
#   FileInlet        文件（回放同一路径）
#   StreamInlet      流基类（push/pull 队列，超限丢最旧并计数）
#   UdpInlet         UDP 端点（readyRead → push）
#   TcpInlet         TCP 监听 / 主动连
#   SerialInlet      串口（Qt SerialPort 模块可用时才编）
#   MemoryInlet      内存（测试与回放片段）
#
# 具体类型由谁登记：组合方（data.load 一侧）调 registerBuiltinInlets()，
# 把 opener 写进 ps_business_registry 的 InletRegistry；机制层不认识它们。
# UDP/TCP 是本库的正式成员，不是可选项；串口按模块有无决定编不编。
find_package(Qt6 REQUIRED COMPONENTS Core Network)
find_package(Qt6 QUIET COMPONENTS SerialPort)

add_library(ps_inlet STATIC
    src/FileInlet.cpp
    src/StreamInlet.cpp
    src/UdpInlet.cpp
    src/TcpInlet.cpp
    src/MemoryInlet.cpp
    include/Inlet.h
    include/FileInlet.h
    include/StreamInlet.h
    include/UdpInlet.h
    include/TcpInlet.h
    include/MemoryInlet.h
)
target_include_directories(ps_inlet PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
# UDP/TCP 是同一份字节语义的另两种上游；Qt Core 之外只要 Network。
target_link_libraries(ps_inlet PUBLIC Qt6::Core Qt6::Network)

# 串口：Qt 装了 SerialPort 才编，缺模块时注册表里就没有 "serial" opener（不放假实现）。
if(TARGET Qt6::SerialPort)
    target_sources(ps_inlet PRIVATE src/SerialInlet.cpp include/SerialInlet.h)
    target_link_libraries(ps_inlet PUBLIC Qt6::SerialPort)
    target_compile_definitions(ps_inlet PUBLIC PS_HAVE_SERIALPORT)
endif()
