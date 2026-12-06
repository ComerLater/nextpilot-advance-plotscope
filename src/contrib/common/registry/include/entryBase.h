#pragma once

// 条目基类：只为两件事——
//   1) 虚析构：条目类型不同，节点转型持有/释放时能安全；
//   2) RegistryNode::get<T>() 的 dynamic_cast 兜底（类型不符返回 nullptr，不读垃圾）。
//
// 不参与索引，不承担多态分发——多态会与解析器 SPI 的纯 C ABI 冲突，
// 这一类"能力/实例/产物"表只用它做转型基类，不做行为扩展。
//
// 无 Qt 依赖：值数据头（DataSource.h / Dataset.h 等）可以只引这一个。
namespace nextpilot::plotscope::workbench {

class EntryBase
{
public:
    virtual ~EntryBase() = default;
};

} // namespace nextpilot::plotscope::workbench
