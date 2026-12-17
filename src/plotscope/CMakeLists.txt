# plotscope 树：产品侧底座与数据平面（业务方言层），与 minimal（对位 VSCode 骨架）平级。
# 层序：base ← dataset。base 只放与 VSCode 对位无关的产品公共类型（Result 等），
# dataset 放数据侧引擎契约（解析器 / uischema / transform 适配），不含 UI 与工作台服务。
#
# 只有全量模式编：本树当前的全部 target（ps_uischema / ps_parser）都只服务外围业务，
# 工作台模式（PS_WORKBENCH_ONLY=ON）的 minimal 闭包不消费它们（同 contrib 段守卫口径）。
add_subdirectory(base)
add_subdirectory(dataset)
