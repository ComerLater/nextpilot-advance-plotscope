# ps_business_registry：业务对象树 + 业务对象注册机制（不是 VSCode platform/registry 的通用 Registry）。
#
# 一个头落地机制四块（从下往上依赖，同头避免互相 include 成环）：
#   RegistryNode.h   EntryBase                 条目基类：虚析构 + get<T>() 转型兜底
#                    OrderedTable<T,Key>       存储：保序/拒重名/可冻结/登记凭据 + 归属
#                    StaticTable<Entry,Key>    静态表门面：全 static + valid() 校验 + 惰性表
#                    RegistryNode              门牌：id+name+area + attach/detach + 取条目出口
#                    PS_AUTO_REGISTER          编译期自注册宏
#                    注册面与命令注册表同构：凭据撤销 / provider 整批撤 / onDidRegister / freeze
#   RegistryTree.h   RegistryTree              树：attach/detach/find(id,name)/findAll(id)
#
# 数据集机制（机制层，不属于任何业务包）：
#   DatasetContract.h  IDataset + Table/Column/ChannelView/ValueType：消费方共用的读契约
#   DatasetRegistry.h  数据集登记表：登记一次（shared_ptr<IDataset>），N 处消费
#
# 字节出入口机制（同样是机制层，不认具体类型）：
#   InletRegistry.h   入口类型表：id/schemes/extensions + opener（造 shared_ptr<IInlet>）
#   OutletRegistry.h  出口类型表：id/schemes + opener（造 shared_ptr<IOutlet>）
add_library(ps_business_registry STATIC
    src/RegistryTree.cpp
    src/RegistryNode.cpp
    src/DatasetRegistry.cpp
    src/InletRegistry.cpp
    src/OutletRegistry.cpp
    include/RegistryNode.h
    include/RegistryTree.h
    # 数据集读契约：消费方只链本库即可读数据集，不必链接 ps_dataset / ps_kernel；
    # Dataset 在 ps_dataset 里实现 IDataset。
    include/DatasetContract.h
    include/DatasetRegistry.h
    # 字节出入口登记表：只按 scheme 找 opener，不认识 file/udp 这些具体类型。
    include/InletRegistry.h
    include/OutletRegistry.h
)
target_include_directories(ps_business_registry PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include ${CMAKE_SOURCE_DIR}/src/contrib/common/include ${CMAKE_SOURCE_DIR}/src)
# registry 只认登记表结构（Entry 自带 valid()），不链契约库、不认识 IInlet/IOutlet 实现：
# 具体类型由提供方（ps_inlet / ps_outlet 的注册 TU）登记进来，依赖方向是 实现 -> 机制。
target_link_libraries(ps_business_registry PUBLIC Qt6::Core ps_foundation)
set_target_properties(ps_business_registry PROPERTIES AUTOMOC ON)
