find_package(Qt6 REQUIRED COMPONENTS Core Widgets Gui Network)

# 数据工作台贡献：进程级数据中枢 + 数据命令 + Ribbon + 状态栏。
# 按 VSCode 工作台贡献 1:1 接入：构造注入 ServicesAccessor，运行层注册拿 IDisposable，
# dispose 精确撤销。老 DataModule（PS_REGISTER_EXTENSION/IWorkspace/Intent）是死代码，已退役。
#
# OBJECT 库：自注册依赖 TU 静态对象的构造函数；静态库会丢弃未被引用的
# 目标文件，导致注册静默失效。
add_library(ps_contrib_dataset OBJECT
    DataService.cpp DataService.h
    DataDialogs.cpp DataDialogs.h
    DataContribution.cpp DataContribution.h
    DataTableEditorProvider.cpp DataTableEditorProvider.h
    DataTableEditorContribution.cpp DataTableEditorContribution.h
    DataFileViewerProvider.cpp DataFileViewerProvider.h
    DataFileViewerContribution.cpp DataFileViewerContribution.h
    DataLoadContribution.cpp DataLoadContribution.h
    DataExplorerContribution.cpp DataExplorerContribution.h
    LiveSession.cpp LiveSession.h
    XlsxWriter.cpp XlsxWriter.h
    recording/Sink.cpp recording/Sink.h
    recording/Recorder.cpp recording/Recorder.h
    recording/RawCodec.cpp recording/RawCodec.h
    recording/McapCodec.cpp recording/McapCodec.h
    recording/RecordingFormat.cpp recording/RecordingFormat.h
    recording/RecordingBackend.cpp recording/RecordingBackend.h
    recording/RecordSessionManager.cpp recording/RecordSessionManager.h
)
target_include_directories(ps_contrib_dataset PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
# 数据表格/数据集树用 QTableView/QTreeView（Widgets），但只在 GUI 产物链接；CLI 补链 Widgets 符号不建窗口。
# ps_context/ps_parsers_builtin：data.load 摄取链（编排器 + 内置解析器自注册）。
target_link_libraries(ps_contrib_dataset PUBLIC ps_minimal ps_dataset ps_context ps_parsers_builtin
                      ps_data_tablemodel Qt6::Widgets Qt6::Network)
set_target_properties(ps_contrib_dataset PROPERTIES AUTOMOC ON POSITION_INDEPENDENT_CODE ON)

# 表格查看模型（纯 QtCore，懒加载分页）：headless 测试只链它，不拖 Widgets。
add_library(ps_data_tablemodel STATIC DataTableModel.cpp DataTableModel.h)
target_include_directories(ps_data_tablemodel PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(ps_data_tablemodel PUBLIC ps_dataset Qt6::Core)
set_target_properties(ps_data_tablemodel PROPERTIES AUTOMOC ON POSITION_INDEPENDENT_CODE ON)
