# dataset/common：数据侧公共契约与底座（解析器契约 / 参数表单元数据 / 变换算子）。
# 三层都只许引 plotscope/base 与 qcodeLite 的 base/platform，不许引 src/contrib。
add_subdirectory(parser)
add_subdirectory(uischema)
add_subdirectory(transform)
