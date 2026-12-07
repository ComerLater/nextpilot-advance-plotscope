#pragma once

// 对位 VSCode editor/common/model.ts：ITextModel / ITextSnapshot 契约。
// C++ 承载：纯接口。行号基准 1-based（对位基准 getLineContent(lineNumber:number)）。
// 本仓 dataset 通道经 ChannelTextModel 实现此接口：逻辑行=t,value；snapshot 为视口
// LOD 投影（x,min,max）。minimal 侧只认文本行语义，不认识 dataset——保持零业务壳纯净。
// 方法名逐字对齐基准。

#include "base/common/event.h"
#include "base/common/lifecycle.h"
#include "base/common/uri.h"

#include <QString>

namespace nextpilot::plotscope::editor {

// 对位基准 ITextSnapshot（model.ts:698）：内容快照，read() 返回文本。
class ITextSnapshot
{
public:
    virtual ~ITextSnapshot() = default;
    // 对位基准 read(): string | null。
    virtual QString read() const = 0;
};

// 对位基准 ITextModel（model.ts 接口子集）。
// 事件用 foundation::Event<void>（C++ 零参数特化）；onDidChangeContent 对位基准
// ITextModel.onDidChangeContent（model.ts:1329），此处简化为 void（无变更事件载荷）。
class ITextModel
{
public:
    virtual ~ITextModel() = default;

    // 对位基准 readonly uri: URI。
    virtual const foundation::URI &uri() const = 0;

    // 对位基准 getVersionId(): number。数据代际版本号。
    virtual int getVersionId() const = 0;

    // 对位基准 getValue(eol?, preserveBOM?): string。C++ 省略 eol/BOM 参数。
    virtual QString getValue() const = 0;

    // 对位基准 createSnapshot(preserveBOM?): ITextSnapshot。
    virtual std::unique_ptr<ITextSnapshot> createSnapshot() const = 0;

    // 对位基准 getLineCount(): number。
    virtual int getLineCount() const = 0;

    // 对位基准 getLineContent(lineNumber): string（1-based）。
    virtual QString getLineContent(int lineNumber) const = 0;

    // 对位基准 isReadonly(): boolean（本仓只需 bool，不需要 IMarkdownString）。
    virtual bool isReadonly() const = 0;

    // 对位基准 onDidChangeContent: Event。
    virtual foundation::Event<void> onDidChangeContent() const = 0;

    // 对位基准 onWillDispose: Event<void>。
    virtual foundation::Event<void> onWillDispose() const = 0;

    // 对位基准 dispose(): void。
    virtual void dispose() = 0;
};

} // namespace nextpilot::plotscope::editor
