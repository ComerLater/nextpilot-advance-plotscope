#pragma once

// DataExplorer 视图层入口：数据源树 widget 工厂 + views 声明。
// 从 DataExplorerContribution.cpp 拆出，供贡献层装配视图时使用。

#include "workbench/common/views.h"
#include "workbench/services/editor/common/editorService.h"

class QWidget;

namespace nextpilot::plotscope::data {
class IDatasetService;
}
namespace nextpilot::plotscope::notification {
class INotificationService;
}
namespace nextpilot::plotscope::dialogs {
class IFileDialogService;
}

namespace nextpilot::plotscope::contrib::data {

// 构造数据源树 widget。editors 可为 nullptr（仅双击降级开表时用到）；parent 为停靠宿主。
// service/notify 由调用方经契约解析后传入，widget 不读进程级全局函数；notify 可为 nullptr（headless）。
QWidget *createDataSourceTree(nextpilot::plotscope::workbench::IEditorService *editors,
                              nextpilot::plotscope::data::IDatasetService *service,
                              nextpilot::plotscope::notification::INotificationService *notify,
                              nextpilot::plotscope::dialogs::IFileDialogService *fileDialogs, QWidget *parent);

// 数据集树容器的 viewsContainers/views 声明（对位 VSCode contributes.views）。
nextpilot::plotscope::workbench::IExtensionContributions declaredViews();

} // namespace nextpilot::plotscope::contrib::data
