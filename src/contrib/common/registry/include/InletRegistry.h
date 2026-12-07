#pragma once

#include "RegistryNode.h"

#include <QString>
#include <QStringList>

#include <functional>
#include <memory>

namespace nextpilot::plotscope::byteio {

class IInlet;

// 入口描述符（知识资产）：**怎么把某个 origin 打开成 IInlet**。
//
// 这里的 id 是入口类型 id（"file" / "udp" / "serial" …），由具体模块注册；
// 机制层不认识任何具体类型，只负责按 scheme（origin 里冒号前的部分）找到 opener。
//
// 为什么不是 RegistryNode：入口类型是**启动期填满、之后只读**的知识，进程一份，
// 没有运行时实例生命周期——用 StaticTable（同命令注册表）：凭据撤销 / provider 整批撤 /
// onDidRegister 增量通知 / freeze 冻结。
struct InletDescriptor
{
    QString id;
    QStringList schemes;    // 该入口能接的 origin 前缀（"file"、"udp"、"serial" …）
    QStringList extensions; // 便于按扩展名推断（"ulg"、"csv" …），可空
    // 打开一个 origin；失败返回 nullptr 并写 err。origin 原样传入，不做归一化。
    std::function<std::shared_ptr<IInlet>(const QString &origin, QString *err)> open;

    bool valid() const { return !id.isEmpty() && static_cast<bool>(open); }
};

using InletTable = nextpilot::plotscope::workbench::StaticTable<InletDescriptor>;

// 按 origin 的 scheme 找 opener：scheme = origin 里第一个 ':' 之前的部分。
// 找不到返回 nullptr（调用方决定报错口径）；err 透传 opener 的失败原因。
std::shared_ptr<IInlet> openInlet(const QString &origin, QString *err = nullptr);

// 按扩展名反查入口类型 id（"ulg" → "file"），找不到返回空串。
QString inletIdForExtension(const QString &extension);

} // namespace nextpilot::plotscope::byteio
