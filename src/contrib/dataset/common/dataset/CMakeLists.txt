# ps_dataset：数据地基（Dataset 门面 + DataRepository 仓库）
#
# 只依赖 Rust kernel（ps_kernel，源码就在本目录 kernel/）+ Qt Core + ps_foundation（errors.h），
# 本库是 Rust 内核在 C++ 侧的门面：C ABI（ps-abi）+ Dataset/DataRepository 的 C++ 包装。
# 不碰 core 任何业务类型（source / parser / intent / 飞行 / CAN）。
# 任何想用数据模型的消费者可只链本库，不必吞下整个 ps_context。
add_library(ps_dataset STATIC
    src/Dataset.cpp
    src/DatasetRegistry.cpp
    src/SourceRegistry.cpp
    include/Dataset.h
    include/DatasetRegistry.h
    include/Source.h
    include/DataSource.h
    include/SourceRegistry.h
    include/ChannelMime.h
    include/IngestChannel.h
)

# src/ 根：DatasetRegistry.h include "contrib/common/result.h" 等跨层头走完整路径。
target_include_directories(ps_dataset PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include ${CMAKE_SOURCE_DIR}/src)
# ps_kernel: Rust ps-abi（Dataset 的 C ABI 门）；ps_foundation: errors.h（DataRepository 返回类型）。
# ps_business_registry: RegistryTree/TypedRegistry（DatasetRegistry/SourceRegistry 上树）。
# Qt6::Gui：ChannelMime.h 的 QMimeData 属 QtGui 值类型，不是 Widgets，headless 亦可链。
target_link_libraries(ps_dataset PUBLIC ps_kernel ps_business_registry ps_foundation Qt6::Core Qt6::Gui)
set_target_properties(ps_dataset PROPERTIES AUTOMOC ON)
