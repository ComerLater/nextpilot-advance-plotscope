#pragma once

#include <QByteArray>
#include <QString>

namespace nextpilot::plotscope::byteio {

// 字节出口（Outlet）：**把字节写进后端的对象**——落盘、UDP 发出、串口写出都实现它。
// 写出的内容可能是二进制也可能是文本，**由喂它的那一方决定**，出口不判格式：
//
//   原始字节 tee ──┐
//                  ├──> IOutlet ──> 后端（文件/链路/设备）
//   dataset ─pack──┘
//
// 两个来源者都要能写：录制走 tee（原始 mavlink 字节 → .bin，回放时再喂 inlet）；
// 导出走 pack（dataset 打包成 csv/自定义二进制）。出口自己不知道字节是哪来的。
//
// 为什么叫 outlet 而不是 sink：sink 在仓库里指"下游汇聚"，容易和数据落库混；
// outlet 与 inlet 成对，读代码时一眼看出是字节层面的两端。
//
// 家族（一类一个文件，本头只有契约）：
//   FileOutlet.hpp    文件：追加/覆盖写，录制分片
//   MemoryOutlet.hpp  内存：测试与"结果就在内存里"的场景
//
// 约束：
//   - 只依赖 Qt6::Core；
//   - 缓冲由调用方给，本层不攒全量；write 返回写入字节数，<0 表示出错；
//   - 具体出口类型由模块通过 OutletRegistry 注册 opener，本头不认识它们。
class IOutlet
{
public:
    virtual ~IOutlet() = default;

    // 写一批字节。返回写入字节数；<0 表示出错。
    virtual qint64 write(const char *buf, qint64 size) = 0;

    // 把缓冲区内未落地的数据推出去（无缓冲实现可直接返回 true）。
    virtual bool flush() = 0;

    // 结束写入（录制收尾）；可重复调用。
    virtual void close() = 0;

    // 出口标识（路径 / 端点），用于显示与错误信息。
    virtual QString target() const = 0;
};

} // namespace nextpilot::plotscope::byteio
