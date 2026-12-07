#pragma once

// 数据集契约（机制层）——数据集长什么样、怎么被读。
//
// 位置：contrib/common/registry/include/，与注册机制同住；只依赖 QtCore，
// 不链 Rust kernel、不认识 ulg/csv/任何具体格式，也不认识谁造出了数据集。
//
// 为什么要这一层：
//   同一份数据（比如一个 ulg 解析出来的结果）会被绘图、表格、脚本、标记、导出
//   同时消费。消费方只该认识"能读的数据"，不该被迫链接 Rust kernel 或具体解析器。
//   于是把「共用形状」（表/列/时间/取值）与「读接口」抽成契约：
//     机制层（本头）—— 值类型 + IDataset
//     实现层（ps_dataset）—— Dataset 实现 IDataset，内部转发 Rust kernel 的 C ABI
//     消费层（绘图/脚本/表格/导出）—— 只 include 本头
//
// 边界（写接口时的判据）：
//   1. 只读：写入/追加（appendFrame、setRingBudget、saveCache）是 kernel 专有面，
//      留在 Dataset 上，不进本接口；
//   2. 多消费者都要、且与实现无关，才进本接口；只有一个消费者要的，留在它包里自己处理；
//   3. 不做策略：抽稀上限 cap 由调用方给，接口不替调用方决定精度。

#include <QString>
#include <QStringList>
#include <QVector>

#include <cstdint>
#include <optional>

namespace nextpilot::plotscope::workbench {
class EntryBase;
}

namespace nextpilot::plotscope::dataset {

// 数据集在中枢里的稳定 id（由 DatasetRegistry 分配，永不复用）。
using DatasetId = int;
constexpr DatasetId kInvalidDataset = -1;

// 时间轴统一纳秒（相对首帧/上电的单调 i64）。各来源原始单位在解析入口统一换算到纳秒。
using TimeNs = int64_t;

// 列值类型。数值与 Rust kernel 的 PsValueType **必须一致**（实现侧有 static_assert 锁死），
// 因此本头不必包含 kernel 的 C ABI 头。
enum class ValueType : int
{
    F64 = 0,
    F32 = 1,
    I64 = 2,
    U64 = 3,
    I32 = 4,
    U32 = 5,
    I16 = 6,
    U16 = 7,
    I8 = 8,
    U8 = 9,
    Bool = 10,
    Text = 11
};

const char *valueTypeName(ValueType type);
bool valueTypeIsNumeric(ValueType type);
int valueTypeBytes(ValueType type); // Text 变长返回 0

// 列 schema：只描述，不拥有数据。真正的值在实现侧（kernel 的 typed 列）里。
struct Column
{
    QString name;
    QString unit;
    ValueType type = ValueType::F64;
    int rowCount = 0;
};

// 表 schema：只有元数据，不持有时间轴数组（时间轴在实现侧，O(1) 只投影首尾时间）。
struct Table
{
    QString name;
    int rows = 0;           // 行数
    TimeNs firstTimeNs = 0; // 首行时间；空表为 0
    TimeNs lastTimeNs = 0;  // 末行时间
    QVector<Column> columns;

    int rowCount() const { return rows; }
    int columnIndex(const QString &name) const;
    const Column *column(const QString &name) const;
};

// 有界序列：由 readWindow 现场读取，最多 cap 个点，绝不返回全量。
struct ChannelView
{
    QString table;
    QString column;
    QString name; // 展示名："table.column"
    QString unit;
    ValueType type = ValueType::F64;
    QVector<double> time; // 秒
    QVector<double> value;

    bool empty() const { return time.isEmpty(); }
    int size() const { return qMin(time.size(), value.size()); }
};

// 数据集的读接口：一次实现，N 处消费（绘图、表格、脚本、标记、导出互不认识）。
//
// 实现侧可以是 Rust kernel 门面（内置 Dataset），也可以是插件自定义后端/远程流——
// 只要能把 schema 与时间窗数据交出来。消费方一律只 include 本头。
class IDataset
{
public:
    virtual ~IDataset() = default;

    // 身份
    virtual QString name() const = 0;
    virtual QString format() const = 0;
    // 改名：只改元数据、不动数据。名字属于数据集自身，登记方/宿主改，读方只看。
    virtual void setName(const QString &name) = 0;

    // 结构（纯元数据，O(列数)）
    virtual int tableCount() const = 0;
    virtual const Table *table(int index) const = 0;
    virtual const Table *table(const QString &name) const = 0;
    virtual QStringList tableNames() const = 0;

    // 树上门牌：中枢要把它挂进注册树，需要 EntryBase 节点身份。
    // 只在这一处用到实现侧的节点身份，其余一律走上面的读面。
    virtual nextpilot::plotscope::workbench::EntryBase *entryBase() = 0;

    // 数据代际：每次成功追加递增；消费方比对前后值，未变则派生视图无需重算。
    virtual quint64 generation() const = 0;

    // 有界读取：cap 是硬上限，实现侧负责抽稀；为空/越界返回 nullopt。
    virtual std::optional<ChannelView> readWindow(const QString &table, const QString &column, TimeNs t0Ns, TimeNs t1Ns,
                                                  int cap) const = 0;

    // ---- 便捷读：按全窗/现成元数据推导，实现侧不必重写 ----
    static constexpr int kDefaultWindowPoints = 4096;

    virtual double timeMin() const
    {
        double v = 0.0;
        bool found = false;
        for (int i = 0; i < tableCount(); ++i)
        {
            const Table *t = table(i);
            if (!t || t->rows <= 0)
                continue;
            const double s = static_cast<double>(t->firstTimeNs) / 1e9;
            v = found ? qMin(v, s) : s;
            found = true;
        }
        return v;
    }

    virtual double timeMax() const
    {
        double v = 0.0;
        bool found = false;
        for (int i = 0; i < tableCount(); ++i)
        {
            const Table *t = table(i);
            if (!t || t->rows <= 0)
                continue;
            const double s = static_cast<double>(t->lastTimeNs) / 1e9;
            v = found ? qMax(v, s) : s;
            found = true;
        }
        return v;
    }

    virtual std::optional<ChannelView> channel(const QString &table, const QString &column,
                                               int cap = kDefaultWindowPoints) const
    {
        return readWindow(table, column, static_cast<TimeNs>(timeMin() * 1e9), static_cast<TimeNs>(timeMax() * 1e9),
                          cap);
    }

    virtual std::optional<ChannelView> channel(const QString &qualifiedName, int cap = kDefaultWindowPoints) const
    {
        const int dot = qualifiedName.lastIndexOf(QLatin1Char('.'));
        if (dot <= 0)
            return std::nullopt;
        return channel(qualifiedName.left(dot), qualifiedName.mid(dot + 1), cap);
    }
};

} // namespace nextpilot::plotscope::dataset
