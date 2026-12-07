// MCP stdio 桥契约测试：直接调 mcp::handleRequest 纯函数（不经过 stdin/stdout）。
// 覆盖：initialize / ping / tools/list（schema 转换）/ tools/call 正常与工具失败 /
// 未知 method / notification 不回包 / 坏 JSON 错误码 / 白名单拒绝任意 op。
//
// 测试替身：用本地 CommandsRegistry + 真 AI 工具门面（registerAiToolCommands）+
// data.* stub 命令，注入给 bridge。不依赖已退役的 App/Intent 老机制，
// 也不需要 Workbench 装配——测的是 bridge 协议语义 + 工具门面白名单映射。
#include "mcp_bridge.h"
#include "AiToolsCommands.h"

#include "platform/commands/common/commands.h"
#include "workbench/services/commands/common/commandService.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QVariant>
#include <QVariantMap>

#include <cstdio>

using namespace nextpilot::plotscope;
using namespace nextpilot::plotscope::commands;
using namespace nextpilot::plotscope::mcp;

static int g_pass = 0;
static int g_fail = 0;
#define CHECK(cond)                                                                                                    \
    do                                                                                                                 \
    {                                                                                                                  \
        if (cond)                                                                                                      \
        {                                                                                                              \
            ++g_pass;                                                                                                  \
        }                                                                                                              \
        else                                                                                                           \
        {                                                                                                              \
            ++g_fail;                                                                                                  \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                                            \
        }                                                                                                              \
    } while (0)
#define OK(label) fprintf(stdout, "[ok] %s\n", label)

static QJsonObject req(const QString &method, const QJsonValue &id, const QJsonObject &params = {})
{
    QJsonObject r;
    r[QStringLiteral("jsonrpc")] = QStringLiteral("2.0");
    if (!id.isNull() || !id.isUndefined())
        r[QStringLiteral("id")] = id;
    r[QStringLiteral("method")] = method;
    if (!params.isEmpty())
        r[QStringLiteral("params")] = params;
    return r;
}

static QJsonObject call(const QJsonObject &request, ICommandService &commands)
{
    const QJsonObject resp = handleRequest(request, commands);
    CHECK(resp.value(QStringLiteral("jsonrpc")).toString() == QLatin1String("2.0"));
    return resp;
}

// data.* stub：只为验证门面转发链，返回与真实命令同构的 payload。
static void installDataStubs(CommandsRegistry &registry, QList<std::shared_ptr<base::IDisposable>> &tokens)
{
    tokens.append(std::shared_ptr<base::IDisposable>(
        registry
            .registerCommand(QStringLiteral("data.load"),
                             [](const QVariantMap &args) -> QVariant {
                                 if (args.value(QStringLiteral("path")).toString().isEmpty())
                                     return QVariant();
                                 return QVariant(42); // 模拟 dataset id
                             })
            .release()));
    tokens.append(
        std::shared_ptr<base::IDisposable>(registry
                                               .registerCommand(QStringLiteral("data.remove"),
                                                                [](const QVariantMap &args) -> QVariant {
                                                                    if (args.value(QStringLiteral("id")).toInt() == 1)
                                                                        return QVariant(true); // 已知源 → 成功
                                                                    return QVariant();         // 未知源（含 999）→ 失败
                                                                })
                                               .release()));
    tokens.append(std::shared_ptr<base::IDisposable>(
        registry
            .registerCommand(QStringLiteral("data.series"),
                             [](const QVariantMap &args) -> QVariant {
                                 if (args.value(QStringLiteral("column")).toString().isEmpty())
                                     return QVariant();
                                 const QVariantList t{0.0, 1.0, 2.0};
                                 const QVariantList v{3.0, 4.0, 5.0};
                                 return QVariantMap{{QStringLiteral("count"), 3},
                                                    {QStringLiteral("t"), t},
                                                    {QStringLiteral("v"), v},
                                                    {QStringLiteral("truncated"), true}};
                             })
            .release()));
    tokens.append(std::shared_ptr<base::IDisposable>(
        registry
            .registerCommand(QStringLiteral("data.state"),
                             [](const QVariantMap &) -> QVariant {
                                 return QVariantMap{{QStringLiteral("datasets"), 1}, {QStringLiteral("sources"), 1}};
                             })
            .release()));
}

int main()
{
    CommandsRegistry registry;
    CommandService commands(registry);
    QList<std::shared_ptr<base::IDisposable>> tokens = registerAiToolCommands(registry);
    installDataStubs(registry, tokens);

    // 1. initialize：协议版本 + serverInfo + tools 能力。
    {
        const QJsonObject resp = call(req(QStringLiteral("initialize"), 1), commands);
        const QJsonObject result = resp.value(QStringLiteral("result")).toObject();
        CHECK(result.value(QStringLiteral("protocolVersion")).toString() == QLatin1String("2024-11-05"));
        CHECK(result.value(QStringLiteral("serverInfo")).toObject().value(QStringLiteral("name")).toString() ==
              QLatin1String("plotscope"));
        CHECK(result.value(QStringLiteral("capabilities")).toObject().contains(QStringLiteral("tools")));
        OK("initialize");
    }

    // 2. ping。
    {
        const QJsonObject resp = call(req(QStringLiteral("ping"), 2), commands);
        CHECK(resp.contains(QStringLiteral("result")));
        OK("ping");
    }

    // 3. tools/list：≥10 工具，schema 有 properties/required，inputSchema 类型映射正确。
    {
        const QJsonObject resp = call(req(QStringLiteral("tools/list"), 3), commands);
        const QJsonArray tools =
            resp.value(QStringLiteral("result")).toObject().value(QStringLiteral("tools")).toArray();
        CHECK(tools.size() >= 10);
        bool foundReadSeries = false;
        bool foundRequiredPath = false;
        for (const auto &tv : tools)
        {
            const QJsonObject t = tv.toObject();
            CHECK(!t.value(QStringLiteral("name")).toString().isEmpty());
            CHECK(t.value(QStringLiteral("inputSchema")).toObject().value(QStringLiteral("type")).toString() ==
                  QLatin1String("object"));
            if (t.value(QStringLiteral("name")).toString() == QLatin1String("read_series"))
                foundReadSeries = true;
            const QJsonObject schema = t.value(QStringLiteral("inputSchema")).toObject();
            if (schema.value(QStringLiteral("required")).toArray().contains(QStringLiteral("path")))
                foundRequiredPath = true;
        }
        CHECK(foundReadSeries);   // #215 的 read_series 必须在目录里
        CHECK(foundRequiredPath); // open_file 的 path 必填 → inputSchema.required 类型转换
        OK("tools/list");
    }

    // 4. tools/call 正常路径：read_series 经门面转发到 data.series stub。
    {
        QJsonObject resp = call(req(QStringLiteral("tools/call"), 5,
                                    QJsonObject{{QStringLiteral("name"), QStringLiteral("read_series")},
                                                {QStringLiteral("arguments"),
                                                 QJsonObject{{QStringLiteral("column"), QStringLiteral("battery_v[V]")},
                                                             {QStringLiteral("limit"), 64}}}}),
                                commands);
        const QJsonObject result = resp.value(QStringLiteral("result")).toObject();
        CHECK(!result.value(QStringLiteral("isError")).toBool());
        const QJsonObject payload = QJsonDocument::fromJson(result.value(QStringLiteral("content"))
                                                                .toArray()
                                                                .first()
                                                                .toObject()
                                                                .value(QStringLiteral("text"))
                                                                .toString()
                                                                .toUtf8())
                                        .object();
        // ai.tool.call 的 payload 是 {tool, op, result:{data.series 的字段}}。
        CHECK(payload.value(QStringLiteral("tool")).toString() == QLatin1String("read_series"));
        CHECK(payload.value(QStringLiteral("op")).toString() == QLatin1String("data.series"));
        const QJsonObject inner = payload.value(QStringLiteral("result")).toObject();
        const int count = inner.value(QStringLiteral("count")).toInt();
        CHECK(count == 3);
        CHECK(inner.value(QStringLiteral("t")).toArray().size() == count);
        CHECK(inner.value(QStringLiteral("v")).toArray().size() == count);
        CHECK(inner.value(QStringLiteral("truncated")).toBool());
        OK("tools/call read_series");
    }

    // 5. tools/call 工具失败：unload_file 走 data.remove stub 失败 → isError 而非协议错误。
    {
        const QJsonObject resp =
            call(req(QStringLiteral("tools/call"), 6,
                     QJsonObject{{QStringLiteral("name"), QStringLiteral("unload_file")},
                                 {QStringLiteral("arguments"), QJsonObject{{QStringLiteral("id"), 999}}}}),
                 commands);
        const QJsonObject result = resp.value(QStringLiteral("result")).toObject();
        CHECK(result.value(QStringLiteral("isError")).toBool());
        CHECK(!resp.contains(QStringLiteral("error")));
        OK("tools/call isError");
    }

    // 6. 未知工具 → isError；白名单拒绝任意 op。
    {
        const QJsonObject resp = call(req(QStringLiteral("tools/call"), 7,
                                          QJsonObject{{QStringLiteral("name"), QStringLiteral("kernel_selfcheck")}}),
                                      commands);
        CHECK(resp.value(QStringLiteral("result")).toObject().value(QStringLiteral("isError")).toBool());
        OK("tools/call 未知工具拒绝");
    }

    // 7. 未知 method → -32601。
    {
        const QJsonObject resp = call(req(QStringLiteral("resources/list"), 8), commands);
        CHECK(resp.value(QStringLiteral("error")).toObject().value(QStringLiteral("code")).toInt() == -32601);
        OK("method 未实现");
    }

    // 8. notification（无 id）不回包。
    {
        QJsonObject notify;
        notify[QStringLiteral("jsonrpc")] = QStringLiteral("2.0");
        notify[QStringLiteral("method")] = QStringLiteral("notifications/initialized");
        const QJsonObject resp = handleRequest(notify, commands);
        CHECK(resp.isEmpty());
        OK("notification 静默");
    }

    // 9. errorResponse 直构。
    {
        const QJsonObject resp = errorResponse(QJsonValue::Null, -32700, QStringLiteral("bad"));
        CHECK(resp.value(QStringLiteral("error")).toObject().value(QStringLiteral("code")).toInt() == -32700);
        OK("errorResponse");
    }

    // 10. dispose 对称：撤销所有注册后，tools/call 走 isError（命令不可达）。
    for (auto &token : tokens)
        if (token)
            token->dispose();
    tokens.clear();
    {
        const QJsonObject resp = call(req(QStringLiteral("tools/list"), 9), commands);
        CHECK(resp.value(QStringLiteral("error")).toObject().value(QStringLiteral("code")).toInt() == -32603);
        OK("dispose 对称撤销");
    }

    fprintf(stdout, "ps_test_mcp_bridge: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
