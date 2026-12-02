# workbench/common 按 VSCode 拆成四个契约子目录，各有独立 CMakeLists：
#   actions/       —— ps_actions（MenuId / MenuRegistry，源在 platform/actions/common）
#   contributions/ —— ps_contributions（contributes 解析 + 注册表）
#   views/         —— ps_views（ViewRegistry / ViewContainerLocation）
#   workbench/     —— ps_workbench_common INTERFACE（契约面：只开抽象接口头）
# editor/ 为纯头目录（无 target），经 src/minimal 根以全路径引用，不单独建库。
add_subdirectory(actions)
add_subdirectory(contributions)
add_subdirectory(views)
add_subdirectory(workbench)
