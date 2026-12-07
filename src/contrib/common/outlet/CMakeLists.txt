# ps_outlet：字节出口契约与实现家族（common 的 outlet 半边）。
#
# 「字节写到哪去」只有这一个接口：落盘、UDP 发出、串口写出都实现它。
# 出口不知道字节从哪来——录制走 inlet 的 tee（原始协议字节），导出走 pack（dataset 打包）。
#
# 每一类一个实现文件，本头与实现都不认识业务，也不认识 inlet/parse：
#   IOutlet.hpp       契约
#   FileOutlet        文件（录制分片追加 / 导出覆盖）
#   MemoryOutlet      内存（测试、回环校验）
#
# 具体类型由组合方调 registerBuiltinOutlets() 登记进 OutletRegistry。
add_library(ps_outlet STATIC
    src/FileOutlet.cpp
    src/MemoryOutlet.cpp
    include/Outlet.h
    include/FileOutlet.h
    include/MemoryOutlet.h
)
target_include_directories(ps_outlet PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(ps_outlet PUBLIC Qt6::Core)
