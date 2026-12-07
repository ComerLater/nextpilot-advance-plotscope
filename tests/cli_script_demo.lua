-- plotscope-cli --script 冒烟脚本：验证脚本内 app.call 走 headless command 能力面。
-- data.dataset.* command 注册在 Starting 阶段贡献，headless 装配后即可用。

local id = app.call("data.dataset.add", { name = "cli_smoke" })
assert(type(id) == "number", "data.dataset.add 应返回数值 id")

local list = app.call("data.dataset.list")
assert(type(list) == "table", "data.dataset.list 应返回 table")

print("cli script ok: dataset id = " .. id)
