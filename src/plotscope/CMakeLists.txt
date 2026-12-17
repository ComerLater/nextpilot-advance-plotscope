# plotscope 树：base → platform → dataset → workbench（层序即 add_subdirectory 序）。
# 本阶段 base 层只有头文件（result.h / ErrorCodes 之外的底座），没有 target；
# 有第一个 target 的层先挂进来，缺层不预建空目录。
add_subdirectory(dataset)
add_subdirectory(workbench)
