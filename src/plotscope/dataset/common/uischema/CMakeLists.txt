find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets)

# ps_uischema：业务参数表单/属性面板 metadata 与 schema 引擎（不是 VSCode theme）。
# 只含 core：SchemaEngine / FormSchema / Selection / PropertySchema。
# 渲染件（QtFieldRenderer / MenuIcons）在 plotscope/workbench/common/uischema。
add_library(ps_uischema STATIC
    src/SchemaEngine.cpp
    src/FormSchema.cpp
    src/Selection.cpp
    src/PropertySchema.cpp
    include/ParamSpec.h
    include/FormSchema.h
    include/SchemaEngine.h
    include/Selection.h
    include/PropertySchema.h
)
# 源码 include 用 "plotscope/base/common/result.h" 这类从 src/ 起算的路径，与 ps_dataset 等
# 机制库一致，需把 src/ 根加进 include 路径。
target_include_directories(ps_uischema PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/src)
# 只链真正用到的 foundation：SchemaEngine/FormSchema/Selection/PropertySchema 均不引用
# actions/contributions/views。PUBLIC 只挂 foundation：挂那三个契约层库会触发倒挂
# （机制库 → 契约层），属过度链接。
target_link_libraries(ps_uischema PUBLIC Qt6::Core Qt6::Gui ps_foundation)
set_target_properties(ps_uischema PROPERTIES AUTOMOC ON)
