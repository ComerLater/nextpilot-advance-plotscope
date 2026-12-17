# ps_transform：数据侧变换算子（filter / marker）与其参数面。
# Transform.cpp 把 TransformParam 适配成 uischema::ParamSpec（transformParamSpecs），
# 依赖方向是 transform → uischema，两个库因此各自独立、链接关系即依赖方向。
add_library(ps_transform STATIC
    Transform.cpp
    Transform.h
    FilterOps.h
    MarkerOps.h
)
target_include_directories(ps_transform PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(ps_transform PUBLIC ps_uischema Qt6::Core)
