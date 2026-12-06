// registry 独立验收：只链 ps_registry + Qt6::Core，不链 ps_core。
// 验证泛型容器 CRUD、静态表自注册宏、工厂型条目。

#include "orderedTable.h"
#include "staticTable.h"

#include <QCoreApplication>
#include <QString>
#include <QStringList>

#include <cstdio>
#include <functional>
#include <string>

using nextpilot::plotscope::workbench::OrderedTable;
using nextpilot::plotscope::workbench::StaticTable;

namespace
{
int g_failed = 0;
#define CHECK(cond)                                                            \
    do                                                                         \
    {                                                                          \
        if (!(cond))                                                           \
        {                                                                      \
            std::printf("FAIL line %d: %s\n", __LINE__, #cond);                \
            ++g_failed;                                                        \
        }                                                                      \
    } while (0)

// 测试用的条目类型（静态表要求 valid()：无效条目不收）。
struct Ping
{
    int value;
    bool valid() const { return true; }
};

// 启动期自注册，验证宏在 main 前已登记。
PS_AUTO_REGISTER(Ping, probe, QStringLiteral("builtin"), Ping{42})

// 另一套表，验证不同条目类型互不串表。
using StringTable = OrderedTable<std::string>;
} // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);

    // --- 泛型容器 CRUD ---
    StringTable reg;
    CHECK(reg.isEmpty());
    CHECK(reg.count() == 0);
    CHECK(reg.insert(QStringLiteral("alpha"), std::string("A")));
    CHECK(reg.insert(QStringLiteral("beta"), std::string("B")));
    CHECK(!reg.insert(QStringLiteral("alpha"), std::string("dup"))); // 重复 id：先到者为准
    CHECK(reg.count() == 2);
    CHECK(reg.contains(QStringLiteral("alpha")));
    CHECK(!reg.contains(QStringLiteral("missing")));
    CHECK(reg.find(QStringLiteral("alpha")) != nullptr);
    CHECK(*reg.find(QStringLiteral("alpha")) == "A");
    CHECK(reg.find(QStringLiteral("missing")) == nullptr);
    CHECK(reg.value(QStringLiteral("alpha")) == "A");                     // 值型：缺键返回默认构造
    CHECK(reg.value(QStringLiteral("missing"), std::string("D")) == "D"); // 指针条目用 value 免解引用
    OrderedTable<int *> ptrReg;
    int x = 7;
    CHECK(ptrReg.insert(QStringLiteral("p"), &x));
    CHECK(ptrReg.value(QStringLiteral("p"), nullptr) == &x);
    CHECK(ptrReg.value(QStringLiteral("none"), nullptr) == nullptr);

    auto keys = reg.keys(); // 已按插入序
    CHECK(keys.size() == 2);
    CHECK(keys.at(0) == QStringLiteral("alpha"));
    CHECK(keys.at(1) == QStringLiteral("beta"));

    CHECK(reg.remove(QStringLiteral("alpha")));
    CHECK(!reg.remove(QStringLiteral("alpha"))); // 二次移除返回 false
    CHECK(reg.count() == 1);
    reg.clear();
    CHECK(reg.isEmpty());

    // --- 静态表：宏登记的条目在 main 前已就位 ---
    CHECK(StaticTable<Ping>::count() == 1);
    auto *ping = StaticTable<Ping>::find(QStringLiteral("builtin"));
    CHECK(ping != nullptr);
    if (ping)
        CHECK(ping->value == 42);

    // --- 空 id / 无效条目一律拒收（StaticTable 的前置校验）---
    CHECK(!StaticTable<Ping>::insert(QString(), Ping{1}));
    CHECK(StaticTable<Ping>::count() == 1);

    // --- 工厂型条目（std::function），证明可承载 handler 同型条目 ---
    OrderedTable<std::function<int(int)>> factories;
    CHECK(factories.insert(QStringLiteral("inc"), [](int n) { return n + 1; }));
    auto *fn = factories.find(QStringLiteral("inc"));
    CHECK(fn != nullptr);
    if (fn)
        CHECK((*fn)(9) == 10);

    if (g_failed)
    {
        std::printf("registry_standalone: %d FAILED\n", g_failed);
        return 1;
    }
    std::printf("registry_standalone: ALL PASS\n");
    return 0;
}
