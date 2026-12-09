#pragma once

// 数据源运行时容器：header-only 的普通 QObject 容器，无独立机制/cpp。
//
// 退役说明（架构退约，非改名）：
//   - 旧 SourceTable 是个独立 Registry 类 + cpp，把"打开的 file/udp/live 源"
//     抬成独立注册表；其实 source 就是一次打开的运行时实例（来源 + 解析绑定 +
//     产出的数据集 id + demand 计数），由宿主 service 独占持有即可。
//   - 现在降为 header-only 容器（对位 VSCode service 内部的运行时 map），保留领域
//     API 与 onDidChange 信号（sourceAdded/Removed/Changed），行为零变化。
//
// 所有权：DataSourceInfo 是纯值数据（来源/绑定/demand），不拥有 socket 或解析器
// 实例——那些活状态归 IngestOrchestrator。本表只登记"源实例的描述与关系"。

#include "contrib/common/result.h"
#include "DataSource.h"
#include "base/common/errors.h"
#include "ErrorCodes.h"

#include <QMap>
#include <QObject>
#include <QStringList>
#include <QVariant>
#include <QVector>

#include <algorithm>

namespace nextpilot::plotscope::dataset {

using nextpilot::plotscope::foundation::Result;

class SourceTable : public QObject
{
    Q_OBJECT
public:
    explicit SourceTable(QObject *parent = nullptr) : QObject(parent) {}

Q_SIGNALS:
    void sourceAdded(int id);
    void sourceRemoved(int id);
    void sourceChanged(int id);

public:
    int count() const { return m_sources.count(); }
    QStringList keysAsStrings() const
    {
        QStringList out;
        out.reserve(m_sources.count());
        for (auto it = m_sources.constBegin(); it != m_sources.constEnd(); ++it)
        {
            const DataSourceInfo &info = it.value();
            out.append(!info.name.isEmpty() ? info.name : QString::number(it.key()));
        }
        return out;
    }

    int add(DataSourceInfo info)
    {
        const int id = m_nextId++;
        info.id = id;
        m_sources.insert(id, info);
        Q_EMIT sourceAdded(id);
        return id;
    }

    Result<int> addWithStableId(DataSourceInfo info, int id)
    {
        if (id < 0)
            return nextpilot::plotscope::foundation::fail(nextpilot::plotscope::foundation::err::Id,
                                                          QStringLiteral("数据源 id 非法"));
        if (m_sources.contains(id))
            return nextpilot::plotscope::foundation::fail(nextpilot::plotscope::foundation::err::DupId,
                                                          QStringLiteral("数据源 id 已存在: %1").arg(id));
        info.id = id;
        m_sources.insert(id, info);
        if (id >= m_nextId)
            m_nextId = id + 1;
        Q_EMIT sourceAdded(id);
        return id;
    }

    bool update(int id, const DataSourceInfo &info)
    {
        auto it = m_sources.find(id);
        if (it == m_sources.end())
            return false;
        DataSourceInfo updated = info;
        updated.id = id; // id 不可变
        it.value() = updated;
        Q_EMIT sourceChanged(id);
        return true;
    }

    bool setState(int id, SourceState state, const QString &error = QString())
    {
        auto it = m_sources.find(id);
        if (it == m_sources.end())
            return false;
        it.value().state = state;
        it.value().error = error;
        Q_EMIT sourceChanged(id);
        return true;
    }

    // 绑定解析器（扇出：一个源可同时绑定多个；同 parserId 覆盖旧绑定）。
    bool bindParser(int id, const ParserBinding &binding)
    {
        auto it = m_sources.find(id);
        if (it == m_sources.end())
            return false;
        auto &list = it.value().parsers;
        for (ParserBinding &b : list)
        {
            if (b.parserId == binding.parserId)
            {
                b = binding;
                Q_EMIT sourceChanged(id);
                return true;
            }
        }
        list.append(binding);
        Q_EMIT sourceChanged(id);
        return true;
    }

    bool unbindParser(int id, const QString &parserId)
    {
        auto it = m_sources.find(id);
        if (it == m_sources.end())
            return false;
        auto &list = it.value().parsers;
        const auto before = list.size();
        list.erase(std::remove_if(list.begin(), list.end(),
                                  [&parserId](const ParserBinding &b) { return b.parserId == parserId; }),
                   list.end());
        if (list.size() == before)
            return false;
        Q_EMIT sourceChanged(id);
        return true;
    }

    const ParserBinding *parserFor(int id, const QString &parserId) const
    {
        auto it = m_sources.constFind(id);
        if (it == m_sources.constEnd())
            return nullptr;
        for (const ParserBinding &b : it.value().parsers)
            if (b.parserId == parserId)
                return &b;
        return nullptr;
    }

    QVector<ParserBinding> parsersOf(int id) const
    {
        auto it = m_sources.constFind(id);
        return it == m_sources.constEnd() ? QVector<ParserBinding>() : it.value().parsers;
    }

    bool addDataset(int id, int datasetId)
    {
        auto it = m_sources.find(id);
        if (it == m_sources.end())
            return false;
        if (!it.value().datasetIds.contains(datasetId))
            it.value().datasetIds.append(datasetId);
        Q_EMIT sourceChanged(id);
        return true;
    }

    bool removeDataset(int id, int datasetId)
    {
        auto it = m_sources.find(id);
        if (it == m_sources.end())
            return false;
        const bool removed = it.value().datasetIds.removeAll(datasetId) > 0;
        if (removed)
            Q_EMIT sourceChanged(id);
        return removed;
    }

    bool remove(int id, QVector<int> *datasetIds = nullptr)
    {
        auto it = m_sources.constFind(id);
        if (it == m_sources.constEnd())
            return false;
        if (datasetIds)
            *datasetIds = it.value().datasetIds;
        m_sources.remove(id);
        Q_EMIT sourceRemoved(id);
        return true;
    }

    const DataSourceInfo *get(int id) const
    {
        auto it = m_sources.constFind(id);
        return it == m_sources.constEnd() ? nullptr : &it.value();
    }

    int sourceOfDataset(int datasetId) const
    {
        if (datasetId < 0)
            return -1;
        for (const DataSourceInfo &info : m_sources.values())
            if (info.datasetIds.contains(datasetId))
                return info.id;
        return -1;
    }

    int sourceByOrigin(const QString &origin) const
    {
        if (origin.isEmpty())
            return -1;
        for (const DataSourceInfo &info : m_sources.values())
            if (info.origin == origin)
                return info.id;
        return -1;
    }

    QVector<int> ids() const
    {
        QVector<int> out = m_sources.keys().toVector();
        std::sort(out.begin(), out.end());
        return out;
    }

    void clear()
    {
        const auto all = ids();
        for (int id : all)
            remove(id);
    }

    // ---- origin demand 引用计数（恢复布局时挂起等待尚未打开的源）----
    void demandOrigin(const QString &origin)
    {
        if (origin.isEmpty())
            return;
        for (auto &d : m_demands)
            if (d.first == origin)
            {
                ++d.second;
                return;
            }
        m_demands.append({origin, 1});
    }

    void releaseOrigin(const QString &origin)
    {
        for (int i = 0; i < m_demands.size(); ++i)
            if (m_demands.at(i).first == origin)
            {
                if (--m_demands[i].second <= 0)
                    m_demands.removeAt(i);
                return;
            }
    }

    int demandCount(const QString &origin) const
    {
        for (const auto &d : m_demands)
            if (d.first == origin)
                return d.second;
        return 0;
    }

    QStringList demandedOrigins() const
    {
        QStringList out;
        for (const auto &d : m_demands)
            out << d.first;
        return out;
    }

    QStringList unsatisfiedDemands() const
    {
        QStringList out;
        for (const auto &d : m_demands)
            if (sourceByOrigin(d.first) < 0)
                out << d.first;
        return out;
    }

private:
    QMap<int, DataSourceInfo> m_sources;
    QVector<QPair<QString, int>> m_demands; // origin → 需求引用计数（保序）
    int m_nextId = 1;
};

} // namespace nextpilot::plotscope::dataset
