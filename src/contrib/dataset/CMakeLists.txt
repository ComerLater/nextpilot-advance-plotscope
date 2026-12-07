find_package(Qt6 REQUIRED COMPONENTS Core Widgets Gui Network)

# 数据包：数据读写能力（model/kernel）+ 数据源界面（本文件这一半）。
#
#   model/          ps_dataset：Dataset 门面 / DataRepository / 数据源与数据集登记表（L1，先于 core 编）
#   kernel/         Rust 数据平面（ps-abi），只经 ps_kernel.h 一张 C ABI 头进入
#   service/        进程级中枢 DataService 与中枢装配
#   contributions/  注册面：一个类只贡献一件事，各自静态自注册
#   gui/            视图实现：数据源树 / 通道树 / 行委托 / 对话框 / 表格 provider / 懒加载模型
#   live/           实时字节源实现（LiveSession）
#   export/         xlsx 落地实现（XlsxWriter）
#   recording/      录制 sink 实现（raw/mcap × file/udp + 会话管理）
#   ingest/         摄取编排：读字节 → 扇出解析器 → 落库 Dataset（ps_context）
#
# 同一个包两个 add_subdirectory：model 侧只有 Core/Gui（CLI、绘图读数据集不带界面），
# 界面侧要 ps_minimal + Widgets，故在 src/CMakeLists.txt 里晚于工作台编。
#
# OBJECT 库：自注册依赖 TU 静态对象的构造函数；静态库会丢弃未被引用的
# 目标文件，导致注册静默失效。
add_library(ps_contrib_dataset OBJECT
    service/DataService.cpp service/DataService.h
    service/DerivedSeriesStore.cpp service/DerivedSeriesStore.h
    contributions/DataServiceContribution.cpp contributions/DataServiceContribution.h
    contributions/CommandsContribution.cpp contributions/CommandsContribution.h
    contributions/RibbonContribution.cpp contributions/RibbonContribution.h
    contributions/StatusBarContribution.cpp contributions/StatusBarContribution.h
    contributions/DataTableEditorContribution.cpp contributions/DataTableEditorContribution.h
    contributions/DataExplorerContribution.cpp contributions/DataExplorerContribution.h
    gui/DataDialogs.cpp gui/DataDialogs.h
    gui/DataTableEditorProvider.cpp gui/DataTableEditorProvider.h
    live/LiveSession.cpp live/LiveSession.h
    export/XlsxWriter.cpp export/XlsxWriter.h
    recording/Sink.cpp recording/Sink.h
    recording/Recorder.cpp recording/Recorder.h
    recording/RawCodec.cpp recording/RawCodec.h
    recording/McapCodec.cpp recording/McapCodec.h
    recording/RecordingFormat.cpp recording/RecordingFormat.h
    recording/RecordingBackend.cpp recording/RecordingBackend.h
    recording/RecordSessionManager.cpp recording/RecordSessionManager.h
)
# 包内 include 一律裸文件名；分组后把各组目录都挂上，源码不写带路径前缀的 include。
# 摄取流程头（IngestOrchestrator/IngestPipeline）由 ps_context 的 PUBLIC include 转出。
target_include_directories(ps_contrib_dataset PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/service
    ${CMAKE_CURRENT_SOURCE_DIR}/contributions
    ${CMAKE_CURRENT_SOURCE_DIR}/gui
    ${CMAKE_CURRENT_SOURCE_DIR}/live
    ${CMAKE_CURRENT_SOURCE_DIR}/export
)
# 数据表格/数据集树用 QTableView/QTreeView（Widgets），但只在 GUI 产物链接；CLI 补链 Widgets 符号不建窗口。
# ps_context/ps_parsers_builtin：data.load 摄取链（编排器 + 内置解析器自注册）。
target_link_libraries(ps_contrib_dataset PUBLIC ps_minimal ps_dataset ps_context ps_inlet ps_parsers_builtin
                      ps_data_tablemodel Qt6::Widgets Qt6::Network)
set_target_properties(ps_contrib_dataset PROPERTIES AUTOMOC ON POSITION_INDEPENDENT_CODE ON)

# 表格查看模型（纯 QtCore，懒加载分页）：headless 测试只链它，不拖 Widgets。
add_library(ps_data_tablemodel STATIC gui/DataTableModel.cpp gui/DataTableModel.h)
target_include_directories(ps_data_tablemodel PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/gui)
target_link_libraries(ps_data_tablemodel PUBLIC ps_dataset Qt6::Core)
set_target_properties(ps_data_tablemodel PROPERTIES AUTOMOC ON POSITION_INDEPENDENT_CODE ON)
