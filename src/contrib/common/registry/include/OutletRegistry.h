#pragma once

#include "RegistryNode.h"

#include <QString>
#include <QStringList>

#include <functional>
#include <memory>

namespace nextpilot::plotscope::byteio {

class IOutlet;

// 出口描述符（知识资产）：**怎么把某个 target 打开成 IOutlet**。
//
// 与 InletDescriptor 同构：id 是出口类型 id（"file" / "udp" / "serial" …），由具体模块注册；
// 机制层只按 scheme（target 里冒号前的部分）找到 opener，不认识任何具体类型。
//
// 录制后端（RecordingBackend）就是 outlet 的一种：录制不再自建一套注册表，
// 统一到 outlet 类型 + 录制格式（格式选择属解析侧的对称问题，由录制贡献自己声明）。
struct OutletDescriptor
{
    QString id;
    QStringList schemes; // 该出口能写的 target 前缀（"file"、"udp"、"serial" …）
    // 打开一个 target；append 表示续写（录制分片）；失败返回 nullptr 并写 err。
    std::function<std::shared_ptr<IOutlet>(const QString &target, bool append, QString *err)> open;

    bool valid() const { return !id.isEmpty() && static_cast<bool>(open); }
};

using OutletTable = nextpilot::plotscope::workbench::StaticTable<OutletDescriptor>;

// 按 target 的 scheme 找 opener；找不到返回 nullptr。err 透传 opener 的失败原因。
std::shared_ptr<IOutlet> openOutlet(const QString &target, bool append = true, QString *err = nullptr);

// 该出口类型是否已注册。
bool outletRegistered(const QString &id);

} // namespace nextpilot::plotscope::byteio
