#pragma once

#include "FormSchema.h"

#include <QWidget>

#include <functional>

class QFormLayout;

namespace nextpilot::plotscope::uischema {

// 按 FormSchema 生成编辑控件。全仓唯一的 FieldType -> QWidget 映射。
// 递归渲染字段树：布局字段建容器，叶子字段建控件并带 dynamicProperty "fieldKey"。
// 读取值统一走 valueOf/setValue，收集方按 keyOf 过滤。
class QtFieldRenderer
{
public:
    // 把 form 的字段树渲染进 layout。filePicker 供 File 字段的"浏览…"选路径
    // （调用方绑定 VSCode IFileDialogService 契约）；未注入时仍可手输路径，
    // 本渲染件不直连任何原生对话框。回调入参为字段过滤串、返回选中路径（空=取消）。
    static void render(const FormSchema &form, QFormLayout *layout, QWidget *parent,
                       std::function<QString(const QString &filter)> filePicker = {});

    static QVariant valueOf(QWidget *fieldWidget);
    static void setValue(QWidget *fieldWidget, const QVariant &value);
    static QString keyOf(QWidget *fieldWidget);

    // 按 dependsOn 刷新整棵树的启用态。
    static void applyEnabled(const FormSchema &form, QWidget *host);
};

} // namespace nextpilot::plotscope::uischema
