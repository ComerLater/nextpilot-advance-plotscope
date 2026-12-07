// MCP stdio 桥契约测试（doctest）：直接调 mcp::handleRequest 纯函数（不经过 stdin/stdout）。
// 覆盖：initialize / ping / tools/list（schema 转换）/ tools/call 正常与工具失败 /
// 未知 method / notification 不回包 / 坏 JSON 错误码 / 白名单拒绝任意 op。
//
// 测试替身：用本地 CommandsRegistry + 真 AI 工具门面（registerAiToolCommands）+
// data.* stub 命令，注入给 bridge。不依赖已退役的 App/Intent 老机制，
// 也不需要 Workbench 装配——测的是 bridge 协议语义 + 工具门面白名单映射。
#include "doctest/doctest.h"

#include "mcp_bridge.h"
#include "AiToolsCommands.h"

#include "platform/commands/common/commands.h"
#include "workbench/services/commands/common/commandService.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QList>
#include <QVariant>
#include <QVariantMap>

#include <memory>

using namespace nextpilot::plotscope;
using namespace nextpilot::plotscope::commands;
using namespace nextpilot::plotscope::mcp;

namespace {

QJsonObject req(const QString &method, const QJsonValue &id, const QJsonObject &params = {})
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

QJsonObject call(const QJsonObject &request, ICommandService &commands)
{
    const QJsonObject resp = handleRequest(request, commands);
    CHECK(resp.value(QStringLiteral("jsonrpc")).toString() == QLatin1String("2.0"));
    return resp;
}

// data.* stub：只为验证门面转发链，返回与真实命令同构的 payload。
void installDataStubs(CommandsRegistry &registry, QList<std::shared_ptr<base::IDisposable>> &tokens)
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

// 每个用例独立装配：registry + 真 AI 工具门面 + data.* stub。
// 析构统一 dispose 所有注册，避免用例之间残留命令相互干扰。
struct McpEnv
{
    CommandsRegistry registry;
    CommandService commands;
    QList<std::shared_ptr<base::IDisposable>> tokens;

    McpEnv() : commands(registry)
    {
        tokens = registerAiToolCommands(registry);
        installDataStubs(registry, tokens);
    }

    ~McpEnv()
    {
        for (auto &token : tokens)
            if (token)
                token->dispose();
    }
};

} // namespace

TEST_CASE("initialize 返回协议版本 / serverInfo / tools 能力")
{
    McpEnv env;
    const QJsonObject resp = call(req(QStringLiteral("initialize"), 1), env.commands);
    const QJsonObject result = resp.value(QStringLiteral("result")).toObject();
    CHECK(result.value(QStringLiteral("protocolVersion")).toString() == QLatin1String("2024-11-05"));
    CHECK(result.value(QStringLiteral("serverInfo")).toObject().value(QStringLiteral("name")).toString() ==
          QLatin1String("plotscope"));
    CHECK(result.value(QStringLiteral("capabilities")).toObject().contains(QStringLiteral("tools")));
}

TEST_CASE("ping 返回空 result")
{
    McpEnv env;
    const QJsonObject resp = call(req(QStringLiteral("ping"), 2), env.commands);
    CHECK(resp.contains(QStringLiteral("result")));
}

TEST_CASE("tools/list schema 转换：≥10 工具且 required 映射正确")
{
    McpEnv env;
    const QJsonObject resp = call(req(QStringLiteral("tools/list"), 3), env.commands);
    const QJsonArray tools = resp.value(QStringLiteral("result")).toObject().value(QStringLiteral("tools")).toArray();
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
}

TEST_CASE("tools/call read_series 经门面转发到 data.series")
{
    McpEnv env;
    QJsonObject resp = call(req(QStringLiteral("tools/call"), 5,
                                QJsonObject{{QStringLiteral("name"), QStringLiteral("read_series")},
                                            {QStringLiteral("arguments"),
                                             QJsonObject{{QStringLiteral("column"), QStringLiteral("battery_v[V]")},
                                                         {QStringLiteral("limit"), 64}}}}),
                            env.commands);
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
}

TEST_CASE("tools/call 工具失败返回 isError 而非协议错误")
{
    McpEnv env;
    const QJsonObject resp =
        call(req(QStringLiteral("tools/call"), 6,
                 QJsonObject{{QStringLiteral("name"), QStringLiteral("unload_file")},
                             {QStringLiteral("arguments"), QJsonObject{{QStringLiteral("id"), 999}}}}),
             env.commands);
    const QJsonObject result = resp.value(QStringLiteral("result")).toObject();
    CHECK(result.value(QStringLiteral("isError")).toBool());
    CHECK(!resp.contains(QStringLiteral("error")));
}

TEST_CASE("tools/call 未知工具拒绝")
{
    McpEnv env;
    const QJsonObject resp = call(
        req(QStringLiteral("tools/call"), 7, QJsonObject{{QStringLiteral("name"), QStringLiteral("kernel_selfcheck")}}),
        env.commands);
    CHECK(resp.value(QStringLiteral("result")).toObject().value(QStringLiteral("isError")).toBool());
}

TEST_CASE("未知 method 返回 -32601")
{
    McpEnv env;
    const QJsonObject resp = call(req(QStringLiteral("resources/list"), 8), env.commands);
    CHECK(resp.value(QStringLiteral("error")).toObject().value(QStringLiteral("code")).toInt() == -32601);
}

TEST_CASE("notification 无 id 静默不回包")
{
    McpEnv env;
    QJsonObject notify;
    notify[QStringLiteral("jsonrpc")] = QStringLiteral("2.0");
    notify[QStringLiteral("method")] = QStringLiteral("notifications/initialized");
    const QJsonObject resp = handleRequest(notify, env.commands);
    CHECK(resp.isEmpty());
}

TEST_CASE("errorResponse 直构错误码")
{
    const QJsonObject resp = errorResponse(QJsonValue::Null, -32700, QStringLiteral("bad"));
    CHECK(resp.value(QStringLiteral("error")).toObject().value(QStringLiteral("code")).toInt() == -32700);
}

TEST_CASE("dispose 对称撤销后命令不可达")
{
    McpEnv env;
    for (auto &token : env.tokens)
        if (token)
            token->dispose();
    env.tokens.clear();
    const QJsonObject resp = call(req(QStringLiteral("tools/list"), 9), env.commands);
    CHECK(resp.value(QStringLiteral("error")).toObject().value(QStringLiteral("code")).toInt() == -32603);
}
