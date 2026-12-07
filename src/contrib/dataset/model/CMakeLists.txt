# ps_dataset：数据模型（Dataset 门面 + DataRepository 仓库 + 数据源/数据集登记表）
#
# 本包的数据读写半边：只依赖 Rust kernel（ps_kernel，源码在同包的 ../kernel）+ Qt Core/Gui
# + ps_foundation（errors.h）+ ps_business_registry（RegistryNode 机制）。它是 Rust 内核在
# C++ 侧的门面：C ABI（ps-abi）+ Dataset/DataRepository 的 C++ 包装 + 两张登记表。
#
# 不碰任何业务类型（parser / intent / 飞行 / CAN），只认 IDataset / DataSource 契约；
# 只链 Core（QMimeData 属 QtGui 值类型）——绘图页与 CLI 读数据集不会因此拖进 Widgets，
# 数据源 UI 在包的另一半（ps_contrib_dataset），要界面才链它。
#
# 注意：target 名 ps_dataset 由 tools/ci/architecture_contract.py 认领为 L1，改名要同步契约。
add_library(ps_dataset STATIC
    Dataset.cpp
    SourceRegistry.cpp
    DatasetRegistry.cpp
    Dataset.h
    Source.h
    DataSource.h
    SourceRegistry.h
    ChannelMime.h
    IngestChannel.h
    DatasetRegistry.h
)

# 包内 include 一律裸文件名；src/ 根留给 "contrib/common/result.h" 这类跨层头走完整路径。
target_include_directories(ps_dataset PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/src)
# ps_kernel: Rust ps-abi（Dataset 的 C ABI 门）；ps_foundation: errors.h（DataRepository 返回类型）；
# ps_business_registry: RegistryNode/EntryBase 机制（登记表挂在节点树上），不含任何具体表。
# Qt6::Gui：ChannelMime.h 的 QMimeData 属 QtGui 值类型，不是 Widgets，headless 亦可链。
target_link_libraries(ps_dataset PUBLIC ps_kernel ps_business_registry ps_foundation Qt6::Core Qt6::Gui)
set_target_properties(ps_dataset PROPERTIES AUTOMOC ON)
