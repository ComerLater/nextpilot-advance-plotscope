# ps_business_registry：业务对象树（不是 VSCode platform/registry 的通用 Registry）。
# 四文件、三层职责：
#   orderedTable.h   OrderedTable<T,Key>  纯容器：保序/拒重名/冻结，无身份、不上树
#   registryNode.h   RegistryNode         门牌：id+name+attach/detach + 取条目出口
#   registryTree.h   RegistryTree         树：attach/detach/find(id,name)/findAll(id)
#   staticTable.h    StaticTable<T,Key>   静态表门面：全 static + valid() 校验 + 惰性表
add_library(ps_business_registry STATIC
    src/registryTree.cpp
    src/registryNode.cpp
    include/orderedTable.h
    include/registryNode.h
    include/registryTree.h
    include/entryBase.h
    include/staticTable.h
)
target_include_directories(ps_business_registry PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include ${CMAKE_SOURCE_DIR}/src/contrib/common/include)
target_link_libraries(ps_business_registry PUBLIC Qt6::Core ps_foundation)
set_target_properties(ps_business_registry PROPERTIES AUTOMOC ON)
