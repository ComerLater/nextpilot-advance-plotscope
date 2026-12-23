#pragma once

// 绘图文档模型：对位 VSCode CustomEditorModel（customEditorInput.ts 的
// ICustomTextEditorModel）。持有 .psplot 规范文档 JSON 与脏态；同一资源跨编辑器组
// 打开时多视图共享一份。保存/另存语义归 PlotDocumentInput（EditorInput），
// 视图只读写模型并通过通知同步，不在 Widget 成员里私藏文档。

#include <QJsonObject>
#include <QString>

#include <functional>
#include <vector>

namespace nextpilot::plotscope::plot {

class PlotDocument
{
public:
    PlotDocument() = default;

    QJsonObject &json() { return m_document; }
    const QJsonObject &json() const { return m_document; }
    // 规范化后接管（旧 canvas/viewType/extraAxes 字段在此迁移）。
    void assign(const QJsonObject &document);
    // 读盘装载；空或损坏文件回落默认文档（不让绘图页崩掉）。
    void loadFrom(const QString &resource);
    // 落盘：只写真实文件资源（untitled:/ 等 scheme 资源不能就地保存）。
    bool saveTo(const QString &resource);

    bool dirty() const { return m_dirty; }
    // 置脏并通知脏态订阅者（视图/输入/工作台页签）。
    void setDirty(bool dirty);

    // 脏态订阅：返回撤销 id。
    int addDirtyListener(std::function<void(bool)> listener);
    // 内容订阅：任意视图改了文档后调用 notifyContentChanged(sourceId)，
    // 除发起者外的视图重渲染同一份模型。
    int addContentListener(std::function<void()> listener);
    void notifyContentChanged(int sourceId);
    // 保存前钩子：视图把瞬时状态（ADS dockState 等）回写进模型。
    int addBeforeSaveHook(std::function<void()> hook);
    void prepareSave();
    void removeListener(int id);

private:
    struct Listener
    {
        int id = 0;
        std::function<void()> fn;
    };
    struct DirtyListener
    {
        int id = 0;
        std::function<void(bool)> fn;
    };

    QJsonObject m_document;
    bool m_dirty = false;
    int m_nextListenerId = 1;
    std::vector<Listener> m_contentListeners;
    std::vector<Listener> m_beforeSaveHooks;
    std::vector<DirtyListener> m_dirtyListeners;
};

// 文档 schema 规范化（旧字段迁移）与默认文档：provider 装载与视图共用同一份口径。
QJsonObject normalizedPlotDocument(const QJsonObject &document);
QJsonObject defaultPlotDocument();

} // namespace nextpilot::plotscope::plot
