#pragma once

// DataFileViewerProvider：把数据文件（*.csv / *.ulog / *.ulg）在编辑器页里直接显示成表格。
//
// 与 DataTableEditorProvider 的区别：后者显示**已在 DataService 注册**的 dataset
// （dataset:/id/table URI）；本 provider 面向**磁盘文件**——双击文件即独立解析成一份
// 临时 Dataset（不进数据源树、不占用源 id），用同一套 DataTableModel 显示，关页即销毁。
//
// 这是"我想看看文件内容、但不想先导入/绘图"诉求的落地。机制对位 VSCode
// CustomTextEditorProvider：owner 命名空间与 viewType 全局唯一，canOpen 运行层裁决，
// 只读（数据文件查看器不提供编辑/保存）。

#include "workbench/common/editor/editorInput.h"

#include <QHash>
#include <QPointer>

#include <memory>

namespace nextpilot::plotscope::dataset {
class Dataset;
}

namespace nextpilot::plotscope::data {

class DataFileViewerProvider final : public workbench::CustomTextEditorProvider
{
public:
    DataFileViewerProvider();
    ~DataFileViewerProvider() override;

    bool canOpen(const workbench::IResourceEditorInput &ref) const override;
    QWidget *createEditor(const workbench::IResourceEditorInput &ref, QWidget *parent) override;
    bool readonly() const override { return true; }

private:
    // 一份文件视图持有一份临时 Dataset（DataTableModel 的生命周期要求它比 model 长寿）。
    // 值语义的 Dataset 是共享句柄（QSharedData 式），放入结构体按 resource 键持有。
    struct ViewContext
    {
        std::shared_ptr<nextpilot::plotscope::dataset::Dataset> dataset;
    };
    QHash<QString, ViewContext> m_contexts;
};

} // namespace nextpilot::plotscope::data
